#include "sky.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f
#define GW 64               /* the colours round: this many across, from the top down */
#define GH 32
#define TW 2048             /* ... and the picture made of them */
#define TH 1024
#define AROUND 48
#define DOWN 24
#define RADIUS 16000.0f
#define HEAD 16.0f          /* (where it is seen from: her head over the floor) */
#define SHEET_AWAY 100.0f   /* a sheet is at least so far from where anyone walks */
#define SHEET_AREA 300.0f
#define SHEET_TEXEL 1.0f    /* ... and its texels are so big (a wall's are a tenth of it) */
#define PLAIN_AREA 4000.0f  /* (one without a texture: so big) */
#define FADE 7.0f           /* degrees its edges fade out over */
#define APART 8             /* so many sheets fade out each on its own, the farthest together */
#define EYES 16             /* the places the way to the open sky is looked for from */

typedef struct Sheet {
    MeshVertex v[3];
    float away;
    int texture, whole;       /* (which sheet it is of: what hangs together) */
    uint8_t group, blend, additive, solid_tex;
} Sheet;

static struct {
    int kind, made;           /* 0 none, 1 from the room's sheets, 2 the plain night */
    SkyPixels px[ROOM_MAX_TEXTURES];
    uint8_t *sheet;           /* a triangle of the room's mesh is a sheet's */
    uint8_t *moving;          /* so is a moving batch */
    int nsheets;
    Vec3 mid;                 /* the middle of where anyone walks, her head's height */
    MeshDraw *rest;           /* the room's draws without them */
    int nrest;
    uint32_t groups[8];       /* the groups shown as it was made */
    float grid[GH][GW][4];    /* r g b (0..1, as the textures have them), weight */
    float away;               /* how far off the sheets are */
    float rough;              /* how much their brightness goes up and down */
    GpuTexture tex;
    GpuMesh mesh;
    MeshVertex *v;
    int nv;
} S;

static void unmade(void) {
    render_texture_free(S.tex);
    render_mesh_free(&S.mesh);
    free(S.v);
    free(S.rest);
    S.tex = 0;
    S.v = NULL;
    S.rest = NULL;
    S.nv = S.nrest = S.kind = S.made = 0;
    memset(&S.mesh, 0, sizeof(S.mesh));
}

void sky_free(void) {
    int i;

    unmade();
    for (i = 0; i < ROOM_MAX_TEXTURES; i++) {
        free(S.px[i].rgba);
    }
    free(S.sheet);
    free(S.moving);
    memset(&S, 0, sizeof(S));
}

static Vec3 corner(const MeshVertex *v) { return vec3(v->x, v->y, v->z); }
static Vec3 middle(Vec3 a, Vec3 b, Vec3 c) { return vec3_scale(vec3_add(vec3_add(a, b), c), 1.0f / 3.0f); }
static int shown(const uint32_t groups[8], int g) { return g == 0 || (groups[g >> 5] >> (g & 31) & 1u); }
static float held(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* where a direction is on the picture: 0..1 round, 0..1 down */
static void place(Vec3 d, float *u, float *v) {
    *u = atan2f(d.x, -d.z) / (2.0f * PI);
    *u -= floorf(*u);
    *v = 0.5f - atan2f(d.y, hypotf(d.x, d.z)) / PI;
}
static Vec3 direction(float u, float v) {
    float yaw = u * 2.0f * PI, pitch = (0.5f - v) * PI;

    return vec3(sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch));
}

/* where the ray from a along d meets the triangle (either side): how far, and w b's and c's part; 0 not */
static float meets(Vec3 a, Vec3 d, Vec3 p, Vec3 q, Vec3 r, float *wq, float *wr) {
    Vec3 e1 = vec3_sub(q, p), e2 = vec3_sub(r, p), h = vec3_cross(d, e2), s = vec3_sub(a, p), k = vec3_cross(s, e1);
    float det = vec3_dot(e1, h), t;

    if (fabsf(det) < 1e-9f) {
        return 0.0f;
    }
    *wq = vec3_dot(s, h) / det;
    *wr = vec3_dot(d, k) / det;
    t = vec3_dot(e2, k) / det;
    return *wq >= 0.0f && *wr >= 0.0f && *wq + *wr <= 1.0f && t > 0.0f ? t : 0.0f;
}

/* ---- which triangles are a sheet's ---- */
static float sBig, sBigAway, sBigTexel;   /* (the biggest left out though it is up and far off: told in the log) */
static int is_sheet(const Room *r, const MeshVertex *v, const MeshDraw *d, const SkyPixels *px, int npx) {
    Vec3 p[7], n;
    float area, st, texel = 1e9f, near = 1e18f;
    int i, k, all;

    if (d->part != MESH_SOLID && d->part != MESH_SEE_THROUGH && d->part != MESH_ANIMATED) {
        return 0;
    }
    for (k = 0; k < 3; k++) {
        p[k] = corner(v + k);
    }
    n = vec3_cross(vec3_sub(p[1], p[0]), vec3_sub(p[2], p[0]));
    area = 0.5f * vec3_len(n);
    if (area < SHEET_AREA) {
        return 0;
    }
    if (d->texture >= 0) {
        if (d->texture >= npx || px[d->texture].rgba == NULL) {
            return 0;
        }
        st = 0.5f * fabsf((v[1].s - v[0].s) * (v[2].t - v[0].t) - (v[2].s - v[0].s) * (v[1].t - v[0].t));
        texel = area / fmaxf(1e-3f, st * (float)px[d->texture].w * (float)px[d->texture].h);
        all = texel >= SHEET_TEXEL;
    } else {
        all = area >= PLAIN_AREA;
    }
    if (!all && area <= sBig) {
        return 0;
    }
    for (k = 0; k < 3; k++) {
        p[3 + k] = vec3_scale(vec3_add(p[k], p[(k + 1) % 3]), 0.5f);
    }
    p[6] = middle(p[0], p[1], p[2]);
    if (p[6].y < S.mid.y && fabsf(n.y) > 0.8f * vec3_len(n)) {   /* (ground far off) */
        return 0;
    }
    for (i = 0; i < r->nav.ntris; i++) {
        const NavTri *t = &r->nav.tris[i];
        Vec3 c = middle(t->v[0], t->v[1], t->v[2]);

        for (k = 0; k < 7; k++) {
            Vec3 e = vec3_sub(p[k], c);

            near = fminf(near, vec3_dot(e, e));
        }
    }
    all = all && near > SHEET_AWAY * SHEET_AWAY;
    if (!all && area > sBig && p[6].y > S.mid.y + 100.0f) {
        sBig = area;
        sBigAway = sqrtf(near);
        sBigTexel = texel;
    }
    return all;
}

void sky_find(const Room *r, SkyPixels *px, int npx) {
    Vec3 lo = vec3(1e9f, 1e9f, 1e9f), hi = vec3(-1e9f, -1e9f, -1e9f);
    uint8_t keep[ROOM_MAX_TEXTURES] = {0};
    MeshVertex *mv;
    MeshDraw *md;
    int i, k, n;

    sky_free();
    sBig = sBigAway = sBigTexel = 0.0f;
    if (r->nav.ntris <= 0) {
        return;
    }
    for (i = 0; i < r->nav.ntris; i++) {
        for (k = 0; k < 3; k++) {
            Vec3 p = r->nav.tris[i].v[k];

            lo = vec3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
            hi = vec3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
        }
    }
    S.mid = vec3_scale(vec3_add(lo, hi), 0.5f);
    S.mid.y += HEAD;
    npx = npx < ROOM_MAX_TEXTURES ? npx : ROOM_MAX_TEXTURES;
    S.sheet = calloc((size_t)r->mesh.nv / 3 + 1, 1);
    S.moving = calloc((size_t)r->mesh.ndyn + 1, 1);
    if (S.sheet == NULL || S.moving == NULL) {
        return;
    }
    for (i = 0; i < r->mesh.nd; i++) {
        const MeshDraw *d = &r->mesh.d[i];

        for (k = d->first; k + 2 < d->first + d->count; k += 3) {
            if (is_sheet(r, &r->mesh.v[k], d, px, npx)) {
                S.sheet[k / 3] = 1;
                S.nsheets++;
                if (d->texture >= 0) {
                    keep[d->texture] = 1;
                }
            }
        }
    }
    mv = malloc(((size_t)r->mesh.ndv * 3 + 1) * sizeof(*mv));
    md = malloc(((size_t)r->mesh.ndyn + 1) * sizeof(*md));
    if (mv != NULL && md != NULL && r->mesh.ndyn > 0) {   /* (a batch: when all of it is) */
        n = roommesh_dynamic(&r->mesh, S.mid, vec3(0, 0, -1), mv, md);
        for (i = 0; i < n; i++) {
            int all = md[i].count >= 3;

            for (k = md[i].first; all && k + 2 < md[i].first + md[i].count; k += 3) {
                all = is_sheet(r, &mv[k], &md[i], px, npx);
            }
            if (all) {
                S.moving[i] = 1;
                S.nsheets += md[i].count / 3;
                if (md[i].texture >= 0) {
                    keep[md[i].texture] = 1;
                }
            }
        }
    }
    free(mv);
    free(md);
    for (i = 0; i < npx; i++) {
        if (keep[i]) {
            S.px[i] = px[i];
            px[i].rgba = NULL;
        }
    }
}

/* the part of the ways up from where she walks (35 and 60 degrees) with nothing there but sheets */
static float open_part(const Room *r) {
    int step = (r->nav.ntris + EYES - 1) / EYES, i, k, w, a, rays = 0, open = 0;

    for (i = 0; i < r->nav.ntris; i += step) {
        const NavTri *t = &r->nav.tris[i];
        Vec3 eye = middle(t->v[0], t->v[1], t->v[2]);

        eye.y += HEAD;
        for (a = 0; a < 24; a++) {
            Vec3 d = direction((float)(a % 12) / 12.0f, 0.5f - (a < 12 ? 35.0f : 60.0f) / 180.0f);
            float wq, wr;
            int hit = 0;

            for (w = 0; w < r->mesh.nd && !hit; w++) {
                const MeshDraw *x = &r->mesh.d[w];

                if ((x->part != MESH_SOLID && x->part != MESH_SEE_THROUGH) || !shown(r->groups, x->group)) {
                    continue;
                }
                for (k = x->first; k + 2 < x->first + x->count && !hit; k += 3) {
                    const MeshVertex *v = &r->mesh.v[k];

                    hit = !S.sheet[k / 3] && meets(eye, d, corner(v), corner(v + 1), corner(v + 2), &wq, &wr) > 0.0f;
                }
            }
            rays++;
            open += !hit;
        }
    }
    return rays > 0 ? (float)open / (float)rays : 0.0f;
}

/* ---- the sheets painted ---- */
static int farther(const void *a, const void *b) {
    float x = ((const Sheet *)a)->away, y = ((const Sheet *)b)->away;

    return x < y ? 1 : x > y ? -1 : ((const Sheet *)a)->whole - ((const Sheet *)b)->whole;
}

static int add_sheet(Sheet *s, const MeshVertex *v, const MeshDraw *d) {
    memcpy(s->v, v, sizeof(s->v));
    s->away = vec3_len(vec3_sub(middle(corner(v), corner(v + 1), corner(v + 2)), S.mid));
    s->texture = d->texture;
    s->group = d->group;
    s->blend = d->blend;
    s->additive = d->additive;
    s->solid_tex = d->solid_tex;
    return 1;
}

static int gather(const Room *r, Sheet *out) {
    MeshVertex *mv = malloc(((size_t)r->mesh.ndv * 3 + 1) * sizeof(*mv));
    MeshDraw *md = malloc(((size_t)r->mesh.ndyn + 1) * sizeof(*md));
    int i, k, n = 0, m;

    for (i = 0; i < r->mesh.nd; i++) {
        const MeshDraw *d = &r->mesh.d[i];

        for (k = d->first; shown(r->groups, d->group) && k + 2 < d->first + d->count; k += 3) {
            if (S.sheet[k / 3] && n < S.nsheets) {
                n += add_sheet(&out[n], &r->mesh.v[k], d);
            }
        }
    }
    if (mv != NULL && md != NULL && r->mesh.ndyn > 0) {
        m = roommesh_dynamic(&r->mesh, S.mid, vec3(0, 0, -1), mv, md);
        for (i = 0; i < m; i++) {
            for (k = md[i].first; S.moving[i] && shown(r->groups, md[i].group) && k + 2 < md[i].first + md[i].count; k += 3) {
                if (n < S.nsheets) {
                    n += add_sheet(&out[n], &mv[k], &md[i]);
                }
            }
        }
    }
    free(mv);
    free(md);
    return n;
}

/* the triangles that meet at a corner put together as sheets, the sheets by how far off they are (the
 * nearer over the farther); how many: `whole` 0 the farthest */
static int put_together(Sheet *s, int n) {
    float *far = malloc(((size_t)n + 1) * sizeof(float));
    int i, k, a, b, sheets = 0;

    if (far == NULL) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        s[i].whole = i;
    }
    for (i = 0; i < n; i++) {
        for (k = i + 1; k < n; k++) {
            int meet = 0, x = i, y = k;

            for (a = 0; a < 9 && !meet; a++) {
                const MeshVertex *p = &s[i].v[a / 3], *q = &s[k].v[a % 3];

                meet = fabsf(p->x - q->x) < 1.0f && fabsf(p->y - q->y) < 1.0f && fabsf(p->z - q->z) < 1.0f;
            }
            if (!meet) {
                continue;
            }
            while (s[x].whole != x) {
                x = s[x].whole = s[s[x].whole].whole;
            }
            while (s[y].whole != y) {
                y = s[y].whole = s[s[y].whole].whole;
            }
            b = x < y ? x : y;
            s[x].whole = s[y].whole = b;
        }
    }
    for (i = 0; i < n; i++) {   /* (each points before itself: the first of its sheet) */
        s[i].whole = s[s[i].whole].whole;
    }
    for (i = 0; i < n; i++) {   /* (each sheet as far off as its middle) */
        float sum = 0;
        int in = 0;

        for (k = 0; k < n; k++) {
            if (s[k].whole == i) {
                sum += s[k].away;
                in++;
            }
        }
        far[i] = in > 0 ? sum / (float)in : 0.0f;
    }
    for (i = 0; i < n; i++) {
        s[i].away = far[s[i].whole];
    }
    free(far);
    qsort(s, (size_t)n, sizeof(*s), farther);
    for (i = 0, a = -1; i < n; i++) {
        if (s[i].whole != a) {
            a = s[i].whole;
            sheets++;
        }
        s[i].whole = sheets - 1;
    }
    for (i = 0; i < n && sheets > APART; i++) {
        s[i].whole = s[i].whole < sheets - APART ? 0 : s[i].whole - (sheets - APART);
    }
    return sheets < APART ? sheets : APART;
}

/* a texture's colour (0..1) between its texels, repeating */
static void texel(const SkyPixels *p, float s, float t, float out[4]) {
    float x = (s - floorf(s)) * (float)p->w - 0.5f, y = (t - floorf(t)) * (float)p->h - 0.5f;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), i, c;
    float fx = x - (float)x0, fy = y - (float)y0;

    memset(out, 0, 4 * sizeof(float));
    for (i = 0; i < 4; i++) {
        const int xx = (x0 + (i & 1) + p->w) % p->w, yy = (y0 + (i >> 1) + p->h) % p->h;
        const uint8_t *q = p->rgba + 4 * ((size_t)yy * (size_t)p->w + (size_t)xx);
        const float k = ((i & 1) ? fx : 1 - fx) * ((i >> 1) ? fy : 1 - fy) / 255.0f;

        for (c = 0; c < 4; c++) {
            out[c] += k * (float)q[c];
        }
    }
}

/* one onto the picture (r g b and how much of it is covered) */
static void paint(const Sheet *s, uint8_t *pic) {
    const Vec3 a = vec3_sub(corner(&s->v[0]), S.mid), b = vec3_sub(corner(&s->v[1]), S.mid), c = vec3_sub(corner(&s->v[2]), S.mid);
    const Vec3 o = vec3(0, 0, 0), ends[4] = {a, b, c, a};
    const SkyPixels *t = s->texture >= 0 && S.px[s->texture].rgba != NULL ? &S.px[s->texture] : NULL;
    float u0 = 1e9f, u1 = -1e9f, v0 = 1.0f, v1 = 0.0f, first = 0, u, v, wb, wc;
    int i, k, x, y, x0, x1, y0, y1;

    for (k = 0; k < 3; k++) {   /* (its bounds there: a straight edge is bent) */
        for (i = 0; i < 16; i++) {
            place(vec3_add(vec3_scale(ends[k], 1.0f - (float)i / 16.0f), vec3_scale(ends[k + 1], (float)i / 16.0f)), &u, &v);
            if (k == 0 && i == 0) {
                first = u;
            }
            u = u - first > 0.5f ? u - 1.0f : first - u > 0.5f ? u + 1.0f : u;
            u0 = fminf(u0, u);
            u1 = fmaxf(u1, u);
            v0 = fminf(v0, v);
            v1 = fmaxf(v1, v);
        }
    }
    if (meets(o, vec3(0, 1, 0), a, b, c, &wb, &wc) > 0.0f) {   /* (overhead, or below: all round) */
        v0 = 0.0f;
        u0 = 0.0f;
        u1 = 1.0f;
    }
    if (meets(o, vec3(0, -1, 0), a, b, c, &wb, &wc) > 0.0f) {
        v1 = 1.0f;
        u0 = 0.0f;
        u1 = 1.0f;
    }
    x0 = (int)floorf(u0 * TW) - 2;
    x1 = (int)ceilf(u1 * TW) + 2;
    x1 = x1 - x0 > TW ? x0 + TW : x1;
    y0 = (int)held(floorf(v0 * TH) - 2, 0, TH);
    y1 = (int)held(ceilf(v1 * TH) + 2, 0, TH);
    for (y = y0; y < y1; y++) {
        for (x = x0; x < x1; x++) {
            Vec3 d = direction(((float)x + 0.5f) / TW, ((float)y + 0.5f) / TH);
            uint8_t *p = pic + 4 * ((size_t)y * TW + (size_t)((x + 2 * TW) % TW));
            float w[3], col[4] = {1, 1, 1, 1}, vc[4] = {0, 0, 0, 0}, ts = 0, tt = 0, cover;

            if (meets(o, d, a, b, c, &w[1], &w[2]) <= 0.0f) {
                continue;
            }
            w[0] = 1.0f - w[1] - w[2];
            for (k = 0; k < 3; k++) {
                ts += w[k] * s->v[k].s;
                tt += w[k] * s->v[k].t;
                for (i = 0; i < 4; i++) {
                    vc[i] += w[k] * (float)s->v[k].rgba[i] / 128.0f;
                }
            }
            if (t != NULL) {
                texel(t, ts, tt, col);
            }
            cover = held((s->solid_tex ? 1.0f : col[3]) * vc[3], 0.0f, 1.0f);
            cover = s->blend || s->additive ? cover : cover < 1.0f / 255.0f ? 0.0f : 1.0f;
            for (i = 0; i < 3; i++) {
                float in = held(col[i] * vc[i], 0.0f, 1.0f) * 255.0f, was = (float)p[i];

                p[i] = (uint8_t)held(s->additive ? was + in * cover : was * (1.0f - cover) + in * cover, 0.0f, 255.0f);
            }
            if (!s->additive) {
                p[3] = (uint8_t)held((float)p[3] + (255.0f - (float)p[3]) * cover + 0.5f, 0.0f, 255.0f);
            }
        }
    }
}

/* a small picture (w x h, n floats a place) between its places at x y of a TW x TH one */
static float between(const float *a, int w, int h, int n, int c, int x, int y) {
    float gx = ((float)x + 0.5f) * (float)w / TW - 0.5f, gy = ((float)y + 0.5f) * (float)h / TH - 0.5f;
    int x0 = (int)floorf(gx), y0 = (int)floorf(gy), y1 = y0 + 1 < h ? y0 + 1 : h - 1, x1 = (x0 + 1) % w;
    float fx = gx - (float)x0, fy = gy - (float)y0;

    x0 = (x0 + w) % w;
    y0 = y0 < 0 ? 0 : y0;
    return (a[(y0 * w + x0) * n + c] * (1 - fx) + a[(y0 * w + x1) * n + c] * fx) * (1 - fy) +
           (a[(y1 * w + x0) * n + c] * (1 - fx) + a[(y1 * w + x1) * n + c] * fx) * fy;
}

/* the colours of what is painted, place by place, and how uneven they are */
static void take_colours(const uint8_t *pic) {
    double sum = 0, squares = 0, n = 0;
    int x, y, c;

    for (y = 0; y < TH; y++) {
        for (x = 0; x < TW; x++) {
            const uint8_t *p = pic + 4 * ((size_t)y * TW + (size_t)x);
            float *g = S.grid[y * GH / TH][x * GW / TW], l = 0;

            if (p[3] < 250) {
                continue;
            }
            for (c = 0; c < 3; c++) {
                g[c] += (float)p[c] / 255.0f;
                l += (float)p[c] / 765.0f;
            }
            g[3] += 1.0f;
            sum += l;
            squares += l * l;
            n++;
        }
    }
    if (n > 0) {
        double mean = sum / n, var = squares / n - mean * mean;

        S.rough = mean > 0.01 ? held((float)(sqrt(var > 0 ? var : 0) / mean), 0.06f, 0.35f) : 0.06f;
    }
}

/* how much of the picture shows at each place of a small one: all inside a sheet, nothing at its edge */
#define EW 256
#define EH 128
static void edges(const uint8_t *pic, float *out) {
    static float in[EH][EW], mid[EH][EW];
    const int down = (int)(FADE / 180.0f * EH + 0.5f);
    int x, y, k;

    memset(in, 0, sizeof(in));
    for (y = 0; y < TH; y++) {
        for (x = 0; x < TW; x++) {
            in[y * EH / TH][x * EW / TW] += (float)pic[4 * ((size_t)y * TW + (size_t)x) + 3] / (255.0f * (TW / EW) * (TH / EH));
        }
    }
    for (y = 0; y < EH; y++) {   /* (wider near the poles, where a step round is a smaller one) */
        int wide = (int)(FADE / 360.0f * EW / fmaxf(0.06f, cosf((0.5f - ((float)y + 0.5f) / EH) * PI)) + 0.5f);

        wide = wide > EW / 2 - 1 ? EW / 2 - 1 : wide;
        for (x = 0; x < EW; x++) {
            mid[y][x] = 1.0f;
            for (k = -wide; k <= wide; k++) {   /* (the least of it: how far in from its edge) */
                float far = (float)abs(k) / (float)(wide + 1);

                mid[y][x] = fminf(mid[y][x], fmaxf(far, in[y][(x + k + EW) % EW]));
            }
        }
    }
    for (y = 0; y < EH; y++) {
        for (x = 0; x < EW; x++) {
            float least = 1.0f;

            for (k = -down; k <= down; k++) {
                float far = (float)abs(k) / (float)(down + 1);

                least = fminf(least, y + k < 0 || y + k >= EH ? 1.0f : fmaxf(far, mid[y + k][x]));
            }
            out[y * EW + x] = least * least * (3.0f - 2.0f * least);
        }
    }
}

/* the places no sheet covers given their neighbours' colours */
static void spread(void) {
    static float next[GH][GW][3];
    static uint8_t have[GH][GW], got[GH][GW];
    int x, y, c, pass, dx, dy, known = 0;

    for (y = 0; y < GH; y++) {
        for (x = 0; x < GW; x++) {
            float *g = S.grid[y][x];

            have[y][x] = g[3] > 0.0f;
            known += have[y][x];
            for (c = 0; c < 3 && g[3] > 0.0f; c++) {
                g[c] /= g[3];
            }
        }
    }
    while (known > 0 && known < GW * GH) {   /* (outward a place at a time) */
        memcpy(got, have, sizeof(got));
        for (y = 0; y < GH; y++) {
            for (x = 0; x < GW; x++) {
                float sum[3] = {0}, n = 0;

                if (have[y][x]) {
                    continue;
                }
                for (dy = -1; dy <= 1; dy++) {
                    for (dx = -1; dx <= 1; dx++) {
                        int xx = (x + dx + GW) % GW, yy = y + dy;

                        if (yy >= 0 && yy < GH && have[yy][xx]) {
                            for (c = 0; c < 3; c++) {
                                sum[c] += S.grid[yy][xx][c];
                            }
                            n++;
                        }
                    }
                }
                if (n > 0) {
                    for (c = 0; c < 3; c++) {
                        S.grid[y][x][c] = sum[c] / n;
                    }
                    got[y][x] = 1;
                    known++;
                }
            }
        }
        memcpy(have, got, sizeof(have));
    }
    for (pass = 0; pass < 60; pass++) {   /* (and smoothed, the sheets' own places held) */
        for (y = 0; y < GH; y++) {
            const int wide = y < 3 || y >= GH - 3 ? 8 : 1, up = y > 0 ? y - 1 : 0, dn = y < GH - 1 ? y + 1 : y;

            for (x = 0; x < GW; x++) {
                for (c = 0; c < 3; c++) {
                    next[y][x][c] = S.grid[y][x][3] > 0.0f ? S.grid[y][x][c]
                        : 0.25f * (S.grid[up][x][c] + S.grid[dn][x][c] + S.grid[y][(x + wide) % GW][c] + S.grid[y][(x + GW - wide) % GW][c]);
                }
            }
        }
        for (y = 0; y < GH; y++) {
            for (x = 0; x < GW; x++) {
                memcpy(S.grid[y][x], next[y][x], sizeof(next[y][x]));
            }
        }
    }
}

/* no sheet: a night of its own, darker overhead */
static void plain_night(void) {
    int x, y;

    for (y = 0; y < GH; y++) {
        for (x = 0; x < GW; x++) {
            float up = 1.0f - fminf(1.0f, (float)y / (GH / 2));

            S.grid[y][x][0] = 0.25f - 0.10f * up;
            S.grid[y][x][1] = 0.25f - 0.09f * up;
            S.grid[y][x][2] = 0.31f - 0.09f * up;
            S.grid[y][x][3] = 1.0f;
        }
    }
    S.rough = 0.22f;
}

/* ---- clouds: noise in space, so that nothing meets at the back ---- */
static float lattice(int x, int y, int z) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u;

    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 32767.5f - 1.0f;
}
static float noise(Vec3 p) {
    int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z), i;
    float fx = p.x - (float)x, fy = p.y - (float)y, fz = p.z - (float)z, n = 0;

    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    for (i = 0; i < 8; i++) {
        n += lattice(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2)) * (i & 1 ? fx : 1 - fx) * (i & 2 ? fy : 1 - fy) * (i & 4 ? fz : 1 - fz);
    }
    return n;
}

/* the clouds, a quarter the size: how bright, 1 as it is */
#define CW (TW / 4)
#define CH (TH / 4)
static void clouds(float *out) {
    int x, y, i;

    for (y = 0; y < CH; y++) {
        for (x = 0; x < CW; x++) {
            Vec3 d = direction(((float)x + 0.5f) / CW, ((float)y + 0.5f) / CH);
            float low = held(-asinf(d.y) / 0.5f, 0.0f, 1.0f), n = 0, size = 1;

            d = vec3(d.x * 3.0f, d.y * 7.8f, d.z * 3.0f);   /* (flat ones) */
            for (i = 0; i < 5 && low < 1.0f; i++, size *= 0.5f) {
                n += size * noise(d);
                d = vec3_add(vec3_scale(d, 2.03f), vec3(17.1f, 5.3f, 9.7f));
            }
            out[y * CW + x] = (1.0f + n * 1.6f * S.rough * (1.0f - low)) * (1.0f - 0.45f * low);   /* (under the horizon: haze, darker) */
        }
    }
}

static void sphere(void) {
    static const int kAt[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    int i, k;

    S.v = calloc(AROUND * DOWN * 6, sizeof(MeshVertex));
    for (i = 0; S.v != NULL && i < AROUND * DOWN * 6; i++) {
        MeshVertex *v = &S.v[i];
        Vec3 d;

        k = i % 6;
        v->s = (float)(i / 6 % AROUND + kAt[k][0]) / AROUND;
        v->t = (float)(i / 6 / AROUND + kAt[k][1]) / DOWN;
        d = vec3_scale(direction(v->s, v->t), RADIUS);
        v->x = d.x;
        v->y = d.y;
        v->z = d.z;
        v->rgba[0] = v->rgba[1] = v->rgba[2] = v->rgba[3] = 128;
        S.nv++;
    }
    if (S.v != NULL) {
        render_mesh_upload(&S.mesh, S.v, S.nv);
    }
}

/* the room's draws again, each split where a sheet was in it */
static void split(const Room *r) {
    int i, k, n = 0, pass;

    for (pass = 0; pass < 2; pass++) {
        if (pass == 1 && (S.rest = malloc(((size_t)n + 1) * sizeof(MeshDraw))) == NULL) {
            return;
        }
        n = 0;
        for (i = 0; i < r->mesh.nd; i++) {
            const MeshDraw *d = &r->mesh.d[i];
            int from = d->first, end = d->first + d->count;

            for (k = d->first; k <= end; k += 3) {
                if (k + 2 >= end || S.sheet[k / 3]) {
                    int to = k + 2 >= end ? end : k;

                    if (to > from) {
                        if (pass == 1) {
                            S.rest[n] = *d;
                            S.rest[n].first = from;
                            S.rest[n].count = to - from;
                        }
                        n++;
                    }
                    from = k + 3;
                    if (k + 2 >= end) {
                        break;
                    }
                }
            }
        }
    }
    S.nrest = n;
}

/* one sheet, painted alone, laid over the others: its edges faded out */
static void lay(uint8_t *pic, const uint8_t *one, const float *edge) {
    int x, y, c;

    for (y = 0; y < TH; y++) {
        for (x = 0; x < TW; x++) {
            const size_t at = 4 * ((size_t)y * TW + (size_t)x);
            float k, was;

            if (one[at + 3] == 0) {
                continue;
            }
            k = between(edge, EW, EH, 1, 0, x, y) * (float)one[at + 3] / 255.0f;
            was = (float)pic[at + 3] / 255.0f * (1.0f - k);
            for (c = 0; c < 3 && k + was > 0.0f; c++) {   /* (a colour as it is, however much of it shows) */
                pic[at + (size_t)c] = (uint8_t)(((float)one[at + (size_t)c] * k + (float)pic[at + (size_t)c] * was) / (k + was) + 0.5f);
            }
            pic[at + 3] = (uint8_t)((k + was) * 255.0f + 0.5f);
        }
    }
}

static void make(const Room *r) {
    uint8_t *pic = NULL, *one = NULL;
    float *edge = NULL, *cloud = NULL, open;
    Sheet *sheets = NULL;
    double away = 0, weight = 0;
    int x, y, c, i, k, n = 0, whole = 0;

    unmade();
    S.made = 1;
    memcpy(S.groups, r->groups, sizeof(S.groups));
    if (S.sheet == NULL || S.moving == NULL) {
        return;
    }
    open = open_part(r);
    if (open > 0.03f) {
        pic = calloc(TW * TH, 4);
        one = malloc(TW * TH * 4);
        edge = calloc(EW * EH, sizeof(float));
        cloud = malloc(CW * CH * sizeof(float));
        sheets = malloc(((size_t)S.nsheets + 1) * sizeof(*sheets));
    }
    if (pic != NULL && one != NULL && edge != NULL && cloud != NULL && sheets != NULL) {
        memset(S.grid, 0, sizeof(S.grid));
        n = gather(r, sheets);
        whole = put_together(sheets, n);
        n = whole > 0 ? n : 0;
        for (i = 0; i < n; i++) {
            const Sheet *s = &sheets[i];
            float big = vec3_len(vec3_cross(vec3_sub(corner(&s->v[1]), corner(&s->v[0])), vec3_sub(corner(&s->v[2]), corner(&s->v[0])))) / (s->away * s->away);

            away += big * s->away;
            weight += big;
        }
        S.away = weight > 0 ? (float)(away / weight) : 0.0f;
        for (k = 0; k < whole; k++) {
            memset(one, 0, TW * TH * 4);
            for (i = 0; i < n; i++) {
                if (sheets[i].whole == k) {
                    paint(&sheets[i], one);
                }
            }
            edges(one, edge);
            lay(pic, one, edge);
        }
        take_colours(pic);
        S.kind = 2;
        for (i = 0; i < GW * GH; i++) {
            S.kind = S.grid[i / GW][i % GW][3] > 0.0f ? 1 : S.kind;
        }
        if (S.kind == 1) {
            split(r);
        } else {
            plain_night();
        }
        spread();
        clouds(cloud);
        for (y = 0; y < TH; y++) {
            for (x = 0; x < TW; x++) {
                uint8_t *p = pic + 4 * ((size_t)y * TW + (size_t)x);
                float k = (float)p[3] / 255.0f, m = between(cloud, CW, CH, 1, 0, x, y);

                for (c = 0; c < 3; c++) {
                    float own = between(&S.grid[0][0][0], GW, GH, 4, c, x, y) * m * 255.0f;

                    p[c] = (uint8_t)held(own * (1.0f - k) + (float)p[c] * k + (lattice(x, y, c) + 1.0f) * 0.5f, 0.0f, 255.0f);   /* (no bands) */
                }
                p[3] = 255;
            }
        }
        S.tex = render_texture(pic, TW, TH);
        sphere();
    }
    free(pic);
    free(one);
    free(edge);
    free(cloud);
    free(sheets);
    fprintf(stderr, "room %03X: sky: %s; %d of %d triangles in %d sheets, %.0f away; %.0f%% open; fog %d, %.0f to %.0f, %.2f to %.2f; left out %.0f big, %.0f away, texel %.2f\n", r->id,
            S.kind == 1 ? "its sheets carried on" : S.kind == 2 ? "a plain night" : "none", n, S.nsheets, whole, S.away, open * 100.0f,
            gRoomLook.has_fog, gRoomLook.fog_near, gRoomLook.fog_far, gRoomLook.fog_near_color[3], gRoomLook.fog_far_color[3], sBig, sBigAway, sBigTexel);
}

const MeshDraw *sky_rest(const Room *r, int *nd) {
    if (S.kind == 1 && S.rest != NULL && S.tex != 0) {
        *nd = S.nrest;
        return S.rest;
    }
    *nd = r->mesh.nd;
    return r->mesh.d;
}

int sky_took_moving(int i) { return S.kind == 1 && S.tex != 0 && S.moving[i]; }

/* how far the fog leaves it be: it's to be fogged as the sheets are where they stand, not as what is
 * 16000 off (there it may be nothing but fog, a flat grey); a plain night never wholly */
static float unfogged(void) {
    const RoomLook *l = &gRoomLook;
    float full = fminf(1.0f, l->fog_far_color[3]), at, a;

    if (!l->has_fog || full <= 0.0f || l->fog_far <= l->fog_near) {
        return 0.0f;
    }
    at = S.kind == 1 ? held((S.away - l->fog_near) / (l->fog_far - l->fog_near), 0.0f, 1.0f) : 1.0f;
    a = fminf(S.kind == 1 ? 0.95f : 0.85f, l->fog_near_color[3] + (l->fog_far_color[3] - l->fog_near_color[3]) * at);
    return fmaxf(0.0f, 1.0f - a / full);
}

void sky_draw(const Room *r, const Mat4 *view_proj, Vec3 eye) {
    static const uint32_t all[8] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    MeshDraw d = {0};
    Mat4 at = mat4_identity(), mvp;

    if (r->id < 0) {
        return;
    }
    if (!S.made || (S.nsheets > 0 && memcmp(S.groups, r->groups, sizeof(S.groups)) != 0)) {
        make(r);
    }
    if (S.kind == 0 || S.tex == 0 || S.nv == 0) {
        return;
    }
    at.m[12] = eye.x;
    at.m[13] = eye.y;
    at.m[14] = eye.z;
    mvp = mat4_mul(*view_proj, at);
    d.count = S.nv;
    d.part = MESH_SOLID;
    d.solid_tex = 1;
    render_unfogged(unfogged());
    render_mesh_ps2_clip(1);   /* (drawn as the room is) */
    render_mesh_no_reject();
    render_mesh_corners(S.v);
    render_mesh(&S.mesh, &mvp, &d, 1, &S.tex, 1, all);
    render_mesh_ps2_clip(0);
}
