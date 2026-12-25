#include "roommesh.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct Builder {
    RoomMesh *m;
    int capv, capd, capdv, capdyn;
} Builder;

static void add_vertex(Builder *b, const MeshVertex *v) {
    RoomMesh *m = b->m;

    if (m->nv == b->capv) {
        b->capv = b->capv * 2 + 4096;
        m->v = realloc(m->v, (size_t)b->capv * sizeof(MeshVertex));
    }
    m->v[m->nv++] = *v;
}

static MeshDraw *add_draw(Builder *b) {
    RoomMesh *m = b->m;

    if (m->nd == b->capd) {
        b->capd = b->capd * 2 + 256;
        m->d = realloc(m->d, (size_t)b->capd * sizeof(MeshDraw));
    }
    memset(&m->d[m->nd], 0, sizeof(MeshDraw));
    return &m->d[m->nd++];
}

static int32_t i32(const uint8_t *p) {
    int32_t x;

    memcpy(&x, p, 4);
    return x;
}

static float f32(const uint8_t *p) {
    float x;

    memcpy(&x, p, 4);
    return x;
}

/* a batch that moves with the view or animates: its strip as it is, and how it moves */
static void dynamic(Builder *b, int part, const Mat4 *local, int n, uint32_t flags, int32_t extra, int texture,
                    const uint8_t *st, const uint8_t *rgba, const uint8_t *xyz) {
    RoomMesh *m = b->m;
    DynBatch *d;
    int k;

    if (m->ndyn == b->capdyn) {
        b->capdyn = b->capdyn * 2 + 32;
        m->dyn = realloc(m->dyn, (size_t)b->capdyn * sizeof(DynBatch));
    }
    if (m->ndv + n > b->capdv) {
        b->capdv = (m->ndv + n) * 2 + 1024;
        m->dv = realloc(m->dv, (size_t)b->capdv * sizeof(MeshVertex));
    }
    d = &m->dyn[m->ndyn++];
    memset(d, 0, sizeof(*d));
    d->local = *local;
    d->draw.first = m->ndv;
    d->draw.count = n;
    d->draw.texture = texture;
    d->draw.part = (uint8_t)part;
    d->draw.blend = flags & 1;
    d->draw.additive = part == MESH_GLOW && (extra >> 8 & 1);
    d->draw.no_zwrite = part == MESH_GLOW;
    d->draw.group = (uint8_t)(flags >> 24);
    d->draw.mask = part == MESH_BLOOM_MASK;
    if (flags >> 8 & 0xFF) {
        d->parallax = (uint8_t)(1 << (flags >> 8 & 0xF));
        d->billboard = (uint8_t)(1 << (flags >> 12 & 0xF));
    }
    d->no_tri = malloc((size_t)n);
    for (k = 0; k < n; k++) {
        MeshVertex *v = &m->dv[m->ndv++];

        memset(v, 0, sizeof(*v));
        v->x = f32(xyz + k * 16);
        v->y = f32(xyz + k * 16 + 4);
        v->z = f32(xyz + k * 16 + 8);
        v->s = f32(st + k * 8);
        v->t = f32(st + k * 8 + 4);
        memcpy(v->rgba, rgba + k * 4, 4);
        d->no_tri[k] = ((uint32_t)i32(xyz + k * 16 + 12) & 0x8000) != 0;
    }
    if (part == MESH_ANIMATED && n >= 4) {   /* a flip book: its frame is the quad's texture size */
        float lo_u = 1.0f, hi_u = 0.0f, lo_v = 1.0f, hi_v = 0.0f;

        for (k = 0; k < 4; k++) {
            lo_u = fminf(lo_u, f32(st + k * 8));
            hi_u = fmaxf(hi_u, f32(st + k * 8));
            lo_v = fminf(lo_v, f32(st + k * 8 + 4));
            hi_v = fmaxf(hi_v, f32(st + k * 8 + 4));
        }
        d->frames = (int)(flags >> 16 & 0xFF);
        d->frame_ticks = extra & 0xF;
        d->flip_type = (uint8_t)(extra >> 4 & 0xF);
        d->timer = d->frame_ticks;
        d->frame_w = (float)(uint8_t)(uint32_t)(hi_u * 256.0f - lo_u * 256.0f) / 256.0f;
        d->frame_h = (float)(uint8_t)(uint32_t)(hi_v * 256.0f - lo_v * 256.0f) / 256.0f;
        if (d->flip_type >= 4 && d->flip_type <= 6) {   /* glowing: added, no depth written */
            d->draw.blend = 1;
            d->draw.additive = 1;
            d->draw.no_zwrite = 1;
        }
    }
}

/* one batch at p (inside [sec, end)); returns the next batch, or NULL if malformed */
static const uint8_t *batch(Builder *b, int part, const uint8_t *p, const uint8_t *end) {
    int32_t n = i32(p), texture = i32(p + 4), extra = i32(p + 12);
    uint32_t flags = (uint32_t)i32(p + 8);
    const uint8_t *st, *rgba, *xyz, *next;
    static const int kPadRgba[4] = {0, 8, 0, 8}, kPadXyz[4] = {0, 12, 8, 4};
    Mat4 local;
    int i, c;

    if (n < 0 || n > 0x10000) {
        return NULL;
    }
    for (c = 0; c < 4; c++) {   /* row-major in the file */
        for (i = 0; i < 4; i++) {
            local.m[c * 4 + i] = f32(p + 16 + (i * 4 + c) * 4);
        }
    }
    st = p + 16 + 64;
    rgba = st + n * 8 + kPadRgba[n & 3];
    xyz = rgba + n * 4 + kPadXyz[n & 3];
    next = xyz + n * 16;
    if (next > end) {
        return NULL;
    }
    if (part == MESH_ANIMATED || (flags >> 8 & 0xFF) != 0) {   /* it moves: kept apart */
        dynamic(b, part, &local, n, flags, extra, texture, st, rgba, xyz);
        return next;
    }
    {
        MeshDraw *d = add_draw(b);

        d->first = b->m->nv;
        d->texture = texture;
        d->part = (uint8_t)part;
        d->blend = flags & 1;
        d->additive = part == MESH_GLOW && (extra >> 8 & 1);
        d->no_zwrite = part == MESH_GLOW;
        d->group = (uint8_t)(flags >> 24);
        d->mask = part == MESH_BLOOM_MASK;
        for (i = 2; i < n; i++) {
            int k;

            if ((uint32_t)i32(xyz + i * 16 + 12) & 0x8000) {   /* a strip break */
                continue;
            }
            for (k = i - 2; k <= i; k++) {
                MeshVertex v = {0};
                Vec3 pos = mat4_point(&local, vec3(f32(xyz + k * 16), f32(xyz + k * 16 + 4), f32(xyz + k * 16 + 8)));

                v.x = pos.x;
                v.y = pos.y;
                v.z = pos.z;
                v.s = f32(st + k * 8);
                v.t = f32(st + k * 8 + 4);
                memcpy(v.rgba, rgba + k * 4, 4);
                add_vertex(b, &v);
                if (part == MESH_SOLID) {
                    b->m->lo = vec3_min(b->m->lo, pos);
                    b->m->hi = vec3_max(b->m->hi, pos);
                }
            }
        }
        d->count = b->m->nv - d->first;
        if (d->count == 0) {
            b->m->nd--;
        }
    }
    return next;
}

int roommesh_build(RoomMesh *m, const uint8_t *sec, size_t size) {
    Builder b;
    const uint8_t *end = sec + size;
    int part;

    memset(m, 0, sizeof(*m));
    memset(&b, 0, sizeof(b));
    b.m = m;
    m->lo = vec3(1e30f, 1e30f, 1e30f);
    m->hi = vec3(-1e30f, -1e30f, -1e30f);
    if (sec == NULL || size < MESH_PARTS * 4) {
        return 0;
    }
    for (part = 0; part < MESH_PARTS; part++) {
        int32_t off = i32(sec + part * 4);
        const uint8_t *p;

        if (off <= 0 || (size_t)off >= size) {
            continue;
        }
        for (p = sec + off; p + 16 <= end && i32(p) != -1;) {
            p = batch(&b, part, p, end);
            if (p == NULL) {
                roommesh_free(m);
                return 0;
            }
        }
    }
    return 1;
}

int roommesh_build_list(RoomMesh *m, const uint8_t *p, const uint8_t *end, int part) {
    Builder b;

    memset(m, 0, sizeof(*m));
    memset(&b, 0, sizeof(b));
    b.m = m;
    m->lo = vec3(1e30f, 1e30f, 1e30f);
    m->hi = vec3(-1e30f, -1e30f, -1e30f);
    while (p != NULL && p + 16 <= end && i32(p) != -1) {
        p = batch(&b, part, p, end);
    }
    if (p == NULL) {
        roommesh_free(m);
        return 0;
    }
    return 1;
}

void roommesh_free(RoomMesh *m) {
    int i;

    for (i = 0; i < m->ndyn; i++) {
        free(m->dyn[i].no_tri);
    }
    free(m->dyn);
    free(m->dv);
    free(m->v);
    free(m->d);
    memset(m, 0, sizeof(*m));
}

/* ---- the moving batches ---- */

void roommesh_tick(RoomMesh *m) {
    int i;

    for (i = 0; i < m->ndyn; i++) {
        DynBatch *d = &m->dyn[i];

        if (d->frames == 0) {
            continue;
        }
        d->timer = (d->timer - 1) & 0xFF;   /* (a byte, as the game keeps it) */
        if (d->timer != 0) {
            continue;
        }
        d->frame++;
        if (d->frame >= d->frames) {
            d->frame = d->flip_type == 2 ? d->frames - 1 : 0;
        }
        d->timer = d->frame_ticks;
    }
}

static Mat4 basis(Vec3 x, Vec3 y, Vec3 z, Vec3 t) {
    Mat4 r = mat4_identity();

    r.m[0] = x.x; r.m[1] = x.y; r.m[2] = x.z;
    r.m[4] = y.x; r.m[5] = y.y; r.m[6] = y.z;
    r.m[8] = z.x; r.m[9] = z.y; r.m[10] = z.z;
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}

/* where a moving batch is this frame */
static Mat4 placement(const DynBatch *d, Vec3 eye, Vec3 forward) {
    Mat4 m = d->local;
    Vec3 t = vec3(m.m[12], m.m[13], m.m[14]), up = vec3(0, 1, 0);

    if (d->frames > 0 && (d->flip_type == 1 || d->flip_type == 3 || d->flip_type == 4 || d->flip_type == 6)) {
        /* a flip book turned to the eye about its own place (RoomMesh_Billboard) */
        Vec3 z = forward, x, y;
        Mat4 turn;

        if (d->flip_type == 1 || d->flip_type == 6) {
            z = vec3_norm(vec3(z.x, 0.0f, z.z));
        }
        x = vec3_norm(vec3_cross(z, up));
        y = vec3_norm(vec3_cross(x, z));
        turn = basis(x, y, z, vec3(0, 0, 0));
        m.m[12] = m.m[13] = m.m[14] = 0.0f;
        m = mat4_mul(turn, m);
        m.m[12] = t.x;
        m.m[13] = t.y;
        m.m[14] = t.z;
        return m;
    }
    if (d->parallax > 1) {   /* shifted sideways by a part of the eye's position (RoomMesh_PlaceBatch) */
        float k = d->parallax == 2 ? 0.2f : d->parallax == 4 ? 0.25f : d->parallax == 8 ? 0.33f : 0.5f;
        Vec3 side = vec3_norm(vec3_cross(forward, vec3(0, -1, 0)));

        m.m[12] += k * eye.x * side.x;
        m.m[14] += k * eye.z * side.z;
        t = vec3(m.m[12], m.m[13], m.m[14]);
    }
    if (d->billboard == 2 || d->billboard == 4) {   /* facing the eye (mesh_face_eye) */
        Vec3 z = vec3_sub(eye, t), x, y;

        if (d->billboard == 2) {
            z.y = 0.0f;
        }
        z = vec3_norm(z);
        x = vec3_norm(d->billboard == 2 ? vec3_cross(up, z) : vec3_cross(z, vec3(0, -1, 0)));
        y = vec3_norm(vec3_cross(z, x));
        m = basis(x, y, z, t);
    }
    return m;
}

int roommesh_dynamic(const RoomMesh *m, Vec3 eye, Vec3 forward, MeshVertex *out, MeshDraw *draws) {
    int i, nout = 0;

    for (i = 0; i < m->ndyn; i++) {
        const DynBatch *d = &m->dyn[i];
        const MeshVertex *src = &m->dv[d->draw.first];
        Mat4 place = placement(d, eye, forward);
        float du = 0.0f, dv = 0.0f;
        MeshDraw *draw = &draws[i];
        int k, j;

        if (d->frames > 0 && d->draw.count >= 4) {   /* the frame's texture coordinates (RoomMesh_FlipBook) */
            float u[4], hi, lo;
            int whole = 0, past = 0;

            for (k = 0; k < 4; k++) {
                u[k] = src[k].s + (float)d->frame * d->frame_w;
                past |= u[k] > 1.0f;
            }
            du = (float)d->frame * d->frame_w;
            if (past) {
                hi = fmaxf(fmaxf(u[0], u[1]), fmaxf(u[2], u[3]));
                whole = (int)(hi - 1.0f / 16.0f);
                du -= (float)whole;
                lo = fminf(fminf(u[0], u[1]), fminf(u[2], u[3])) - (float)whole;
                if (lo < 0.0f) {
                    du -= lo;
                }
                dv = (float)whole * d->frame_h;
            }
        }
        *draw = d->draw;
        draw->first = nout;
        for (k = 2; k < d->draw.count; k++) {
            if (d->no_tri[k]) {
                continue;
            }
            for (j = k - 2; j <= k; j++) {
                MeshVertex v = src[j];
                Vec3 p = mat4_point(&place, vec3(v.x, v.y, v.z));

                v.x = p.x;
                v.y = p.y;
                v.z = p.z;
                v.s += du;
                v.t += dv;
                out[nout++] = v;
            }
        }
        draw->count = nout - draw->first;
    }
    return m->ndyn;
}

/* ---- draws lying flat on others ---- */

#define FLAT_APART 0.3f     /* room units: so near a plane is in it */
#define FLAT_SHARED 0.5f    /* ... and overlapping by less than this is only touching */
#define FLAT_CELL 128.0f
#define FLAT_BUCKETS 4096
#define FLAT_CELLS 48       /* a triangle over more cells than this is compared with all */
#define FLAT_WORK 30000000  /* comparisons at most (a room far past any of the game's) */

typedef struct FlatTri {
    const MeshVertex *v;
    int draw, axis;
    float n[3], d, size, lo[2], hi[2];
} FlatTri;
typedef struct FlatIn { int tri, next; } FlatIn;

/* the two coordinates left when looking along `axis` */
static void flat_uv(const MeshVertex *v, int axis, float uv[2]) {
    uv[0] = axis == 0 ? v->y : v->x;
    uv[1] = axis == 2 ? v->y : v->z;
}

static int flat_take(FlatTri *t, const MeshVertex *v, int draw) {
    float a[3] = {v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z}, b[3] = {v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z};
    float n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), most;
    int k;

    if (!(len > 1.0f)) {
        return 0;
    }
    /* (a little more for the later axes: the same choice for every triangle of a plane at 45 degrees) */
    most = fabsf(n[0]);
    t->axis = 0;
    for (k = 1; k < 3; k++) {
        if (fabsf(n[k]) * (1.0f + 0.01f * (float)k) > most) {
            most = fabsf(n[k]) * (1.0f + 0.01f * (float)k);
            t->axis = k;
        }
    }
    t->v = v;
    t->draw = draw;
    t->size = len;
    for (k = 0; k < 3; k++) {
        t->n[k] = n[k] / len;
    }
    t->d = t->n[0] * v[0].x + t->n[1] * v[0].y + t->n[2] * v[0].z;
    for (k = 0; k < 3; k++) {
        float uv[2];
        int c;

        flat_uv(&v[k], t->axis, uv);
        for (c = 0; c < 2; c++) {
            t->lo[c] = k == 0 || uv[c] < t->lo[c] ? uv[c] : t->lo[c];
            t->hi[c] = k == 0 || uv[c] > t->hi[c] ? uv[c] : t->hi[c];
        }
    }
    return 1;
}

/* whether a's edges leave a and b apart, seen along the axis */
static int flat_apart(const FlatTri *a, const FlatTri *b) {
    float p[3][2], q[3][2];
    int i, k;

    for (k = 0; k < 3; k++) {
        flat_uv(&a->v[k], a->axis, p[k]);
        flat_uv(&b->v[k], a->axis, q[k]);
    }
    for (i = 0; i < 3; i++) {
        const float *e0 = p[i], *e1 = p[(i + 1) % 3];
        float nx = e1[1] - e0[1], ny = e0[0] - e1[0], len = sqrtf(nx * nx + ny * ny);
        float alo = 0, ahi = 0, blo = 0, bhi = 0;

        if (len < 1e-4f) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            float x = (p[k][0] * nx + p[k][1] * ny) / len, y = (q[k][0] * nx + q[k][1] * ny) / len;

            alo = k == 0 || x < alo ? x : alo;
            ahi = k == 0 || x > ahi ? x : ahi;
            blo = k == 0 || y < blo ? y : blo;
            bhi = k == 0 || y > bhi ? y : bhi;
        }
        if (fminf(ahi, bhi) - fmaxf(alo, blo) < FLAT_SHARED) {
            return 1;
        }
    }
    return 0;
}

static int flat_on(const FlatTri *a, const FlatTri *b) {
    const FlatTri *big = a->size >= b->size ? a : b, *small = big == a ? b : a;
    int k;

    if (a->axis != b->axis || a->lo[0] > b->hi[0] || b->lo[0] > a->hi[0] || a->lo[1] > b->hi[1] || b->lo[1] > a->hi[1]) {
        return 0;
    }
    for (k = 0; k < 3; k++) {
        const MeshVertex *v = &small->v[k];

        if (fabsf(big->n[0] * v->x + big->n[1] * v->y + big->n[2] * v->z - big->d) > FLAT_APART) {
            return 0;
        }
    }
    return !flat_apart(a, b) && !flat_apart(b, a);
}

static unsigned flat_bucket(int axis, int u, int v) {
    return ((unsigned)u * 73856093u ^ (unsigned)v * 19349663u ^ (unsigned)axis * 83492791u) % FLAT_BUCKETS;
}

int roommesh_overlays(RoomMesh *m, int (*layer)(int part)) {
    int n = 0, nbig = 0, nin = 0, most_in = 0, marked = 0, i, j, k, l, last = -1;
    FlatTri *t = malloc((size_t)(m->nv / 3 + 1) * sizeof(*t));
    int *big = malloc((size_t)(m->nv / 3 + 1) * sizeof(*big)), *first = malloc(FLAT_BUCKETS * sizeof(*first));
    uint8_t *on = calloc((size_t)m->nd + 1, (size_t)m->nd + 1);   /* [i * nd + j]: draw i lies on draw j */
    FlatIn *in = NULL;
    long work = 0;

    for (i = 0; t != NULL && i < m->nd; i++) {
        m->d[i].over = 0;
        for (k = m->d[i].first; layer(m->d[i].part) >= 0 && k + 3 <= m->d[i].first + m->d[i].count; k += 3) {
            n += flat_take(&t[n], &m->v[k], i);
        }
    }
    for (i = 0; first != NULL && i < FLAT_BUCKETS; i++) {
        first[i] = -1;
    }
#define FLAT_PAIR(a, b) do { \
        const FlatTri *x_ = &t[a], *y_ = &t[b]; \
        int lx_ = layer(m->d[x_->draw].part), ly_ = layer(m->d[y_->draw].part); \
        const FlatTri *over_ = lx_ > ly_ || (lx_ == ly_ && x_->draw > y_->draw) ? x_ : y_, *under_ = over_ == x_ ? y_ : x_; \
        uint8_t *o_ = &on[(size_t)over_->draw * (size_t)m->nd + (size_t)under_->draw]; \
        work++; \
        if (x_->draw != y_->draw && !*o_) *o_ = (uint8_t)flat_on(x_, y_); \
    } while (0)
    for (i = 0; t != NULL && big != NULL && first != NULL && on != NULL && i < n && work < FLAT_WORK; i++) {
        int u0 = (int)floorf(t[i].lo[0] / FLAT_CELL), u1 = (int)floorf(t[i].hi[0] / FLAT_CELL);
        int v0 = (int)floorf(t[i].lo[1] / FLAT_CELL), v1 = (int)floorf(t[i].hi[1] / FLAT_CELL), u, v;

        for (j = 0; j < nbig; j++) {
            FLAT_PAIR(i, big[j]);
        }
        if ((float)(u1 - u0 + 1) * (float)(v1 - v0 + 1) > FLAT_CELLS) {
            for (j = 0; j < i; j++) {
                FLAT_PAIR(i, j);
            }
            big[nbig++] = i;
            continue;
        }
        for (u = u0; u <= u1; u++) {
            for (v = v0; v <= v1; v++) {
                unsigned b = flat_bucket(t[i].axis, u, v);

                for (j = first[b]; j >= 0; j = in[j].next) {
                    FLAT_PAIR(i, in[j].tri);
                }
                if (nin == most_in) {
                    int more = most_in > 0 ? most_in * 2 : 8192;
                    FlatIn *bigger = realloc(in, (size_t)more * sizeof(*in));

                    if (bigger == NULL) {
                        continue;
                    }
                    in = bigger;
                    most_in = more;
                }
                in[nin] = (FlatIn){i, first[b]};
                first[b] = nin++;
            }
        }
    }
#undef FLAT_PAIR
    /* each one deeper than the deepest it lies on, in the order they are drawn */
    for (l = 0; on != NULL && l >= 0; l = last) {
        int next = -1;

        for (i = 0; i < m->nd; i++) {   /* (the next layer to be drawn) */
            int at = layer(m->d[i].part);

            next = at > last && (next < 0 || at < next) ? at : next;
        }
        for (i = 0; next >= 0 && i < m->nd; i++) {
            if (layer(m->d[i].part) != next) {
                continue;
            }
            for (j = 0; j < m->nd; j++) {
                if (on[(size_t)i * (size_t)m->nd + (size_t)j] && m->d[j].over >= m->d[i].over && m->d[i].over < ROOMMESH_MOST_OVER) {
                    m->d[i].over = (uint8_t)(m->d[j].over < ROOMMESH_MOST_OVER ? m->d[j].over + 1 : ROOMMESH_MOST_OVER);
                }
            }
            marked += m->d[i].over > 0;
        }
        last = next;
    }
    free(t);
    free(big);
    free(first);
    free(on);
    free(in);
    return marked;
}
