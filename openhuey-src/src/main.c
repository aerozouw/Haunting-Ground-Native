/* hg2: start-up and the main loop.
 *
 *   hg2 [options] [data-dir]
 *     --hidden          no window shown (tests, screenshots)
 *     --frames N        stop after N frames
 *     --eval "code"     run Forth after the scripts have loaded (repeatable)
 *     --import disc.iso the disc imported into the library beside the executable, then out
 *     --mod folder|zip  a mod turned on (repeatable; with --test the only mods)
 *     --mods folder     the folder of mods (instead of mods/ beside the library)
 *     --gl33            OpenGL 3.3's way even where 4.6 is there (the low-power path - gl.h; also
 *                       $OPENHUEY_GL=3.3)
 *     --no-title        in a window too, no title: a new game at once (the Android app's self test)
 *     --smooth          60 pictures a second (EXPERIMENTAL: drawn between the game's 30 ticks)
 *     --title           the title even without a window (its tests; else, hidden, a new game at once)
 *     --update          a release updated to the newest build (platform/update.c), then out
 *     --test file.fs    the test file run, headless; its exit status the test's. A quick run: the file
 *                       ends at its `full-suite` (tester) - all of it with --full or $OPENHUEY_FULL_TESTS
 *
 * The game data: a disc image or folder named (read as it is), else the library
 * (platform/library.c), else - with a window - the player is asked for the disc to import.
 *
 * Start-up: the window, the renderer, the Forth system with the engine's words, then
 * ClankForth's prelude, scripts/base.fs and scripts/game.fs - which decide everything else. Each frame: input,
 * game ticks at a fixed 30 a second, the original's frame rate (Forth tasks and hooks), then drawing
 * (only after a tick: the picture is 30 frames a second too). */
#include "core/files.h"
#include "forth.h"
#include "game/sky.h"
#include "game/engine.h"
#include "game/cutscene.h"
#include "game/particles.h"
#include "game/progress.h"
#include "game/things.h"
#include "game/props.h"
#include "game/sprites.h"
#include "game/mods.h"
#include "data/exetables.h"
#include "game/areas.h"
#include "game/exits.h"
#include "hactor/hactor.h"
#include "platform/disc.h"
#include "platform/library.h"
#include "platform/snddrv.h"
#include "platform/update.h"
#include "platform/sound.h"
#include "platform/gl.h"
#include "platform/platform.h"
#include "platform/touch.h"
#include "platform/movie.h"
#include "render/render.h"
#include "render/post.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVALS 16

FORTH_SANITIZER_DEFAULTS   /* (an ASan build: its fake stacks off - ClankForth's tasks switch stacks) */

static int sTestStatus;
static int sFullTests;   /* (a full test run: --full, $OPENHUEY_FULL_TESTS - `full-tests?`) */
static void p_exit_status(Forth *f, Word *w) {   /* ( n -- ) a test's exit status (--test) */
    (void)w;
    sTestStatus = (int)forth_pop(f);
}
/* the touch buttons told what is going on (scripts/touch.fs has the words for what) */
static void p_touch_menu(Forth *f, Word *w) { (void)w; touch_menu((int)forth_pop(f)); }   /* ( bits -- ) a screen is up, answering to these buttons */
static void p_touch_near(Forth *f, Word *w) { (void)w; touch_near((int)forth_pop(f)); }   /* ( what -- ) what the action button does here */
static void p_touch_can(Forth *f, Word *w) { (void)w; touch_can((int)forth_pop(f)); }     /* ( bits -- ) what else she can do now */
static void p_touch_shows(Forth *f, Word *w) { (void)w; forth_push(f, touch_shows((SDL_Scancode)forth_pop(f)) ? -1 : 0); }   /* ( key -- flag ) (tests) a button for it is there */
static void p_touch_look(Forth *f, Word *w) {   /* ( F: -- dx dy ) how far fingers went to look about since last asked (screen heights) */
    float dx, dy;

    (void)w;
    touch_look(&dx, &dy);
    forth_fpush(f, dx);
    forth_fpush(f, dy);
}
static void p_touch_forget(Forth *f, Word *w) { (void)f; (void)w; touch_forget(); }   /* ( -- ) (tests) nothing told yet */

static void p_error_count(Forth *f, Word *w) {   /* ( -- n ) errors raised (not in `catch`) so far */
    (void)w;
    forth_push(f, forth_errors(f));
}

static int sSmooth;   /* --smooth: 60 pictures a second (draw_between) */

typedef struct Options {
    int hidden;
    long frames;   /* 0: run until closed */
    const char *evals[MAX_EVALS];
    int nevals;
    const char *data;
    const char *import; /* --import DISC: the disc imported into the library, then out */
    int update;         /* --update: updated to the newest release, then out */
    int no_title;       /* --no-title */
    int title;          /* --title: the title, hidden too (tests) */
    const char *test;   /* --test FILE: run it after the scripts, headless, and exit with its status */
    int full;           /* --full (or $OPENHUEY_FULL_TESTS): the test file all through, not to its full-suite */
    const char *mods[MAX_EVALS];   /* --mod DIR: a mod's folder, on (the tests' only mods) */
    const char *mods_folder;       /* --mods DIR: the folder of mods instead of <base>mods/ (the tests' too) */
    int nmods;
    int gl33;           /* --gl33: OpenGL 3.3's way (gl.h) */
} Options;

static int parse_options(int argc, char **argv, Options *o) {
    int i;

    memset(o, 0, sizeof(*o));
    o->data = getenv("HG_DATA");   /* (none: the disc chosen before, or ask) */
    o->full = getenv("OPENHUEY_FULL_TESTS") != NULL && strcmp(getenv("OPENHUEY_FULL_TESTS"), "0") != 0;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--hidden") == 0) {
            o->hidden = 1;
        } else if (strcmp(argv[i], "--no-title") == 0) {
            o->no_title = 1;
        } else if (strcmp(argv[i], "--smooth") == 0) {
            sSmooth = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            o->frames = atol(argv[++i]);
        } else if (strcmp(argv[i], "--eval") == 0 && i + 1 < argc && o->nevals < MAX_EVALS) {
            o->evals[o->nevals++] = argv[++i];
        } else if (strcmp(argv[i], "--import") == 0 && i + 1 < argc) {
            o->import = argv[++i];
        } else if (strcmp(argv[i], "--gl33") == 0) {
            o->gl33 = 1;
        } else if (strcmp(argv[i], "--title") == 0) {
            o->title = 1;
        } else if (strcmp(argv[i], "--update") == 0) {
            o->update = 1;
        } else if (strcmp(argv[i], "--mods") == 0 && i + 1 < argc) {
            o->mods_folder = argv[++i];
        } else if (strcmp(argv[i], "--mod") == 0 && i + 1 < argc && o->nmods < MAX_EVALS) {
            o->mods[o->nmods++] = argv[++i];
        } else if (strcmp(argv[i], "--full") == 0) {
            o->full = 1;
        } else if (strcmp(argv[i], "--test") == 0 && i + 1 < argc) {
            o->test = argv[++i];
            o->hidden = 1;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "usage: openhuey [--hidden] [--frames N] [--eval code] [--test file.fs [--full]] [--mod folder|zip] [--mods folder] [--import disc.iso] [--update] [--title] [--no-title] [--smooth] [--gl33] [disc.iso | data folder]\n");
            return 0;
        } else {
            o->data = argv[i];
        }
    }
    return 1;
}

/* the tables only the game's executable has (data/exetables.h): the library's, else read from the
 * executable - on the disc ($HG_EXE, or beside the data folder), else the repository's baserom
 * (the developers') */
static void load_world(World *w) {
    DiscFile *f = files_exist("../exe/doors.bin") ? NULL : disc_exe();
    uint8_t *data = NULL;
    size_t n = 0;
    Exe exe;

    if (files_exist("../exe/doors.bin")) {   /* (a library's: no executable wanted) */
        if (!world_load(w)) {
            fprintf(stderr, "openhuey: the library's exe/doors.bin or rooms.bin is damaged: rooms won't connect\n");
        }
        return;
    }
    if (f != NULL) {
        n = (size_t)disc_file_size(f);
        data = malloc(n);
        if (data != NULL && disc_file_read(f, data, n) != n) {
            free(data);
            data = NULL;
        }
        disc_file_close(f);
    }
    if (data == NULL && HG2_DEFAULT_EXE[0] != 0) {
        data = SDL_LoadFile(HG2_DEFAULT_EXE, &n);
    }
    if (exe_take(&exe, data, n)) {
        exetables_use_exe(&exe);
    }
    if (!world_load(w)) {
        fprintf(stderr, "openhuey: no SLUS_210.75 found (set HG_EXE): rooms won't connect\n");
    }
}

/* the scripts: $HG2_SCRIPTS, the repository's (a developer's build), or beside the executable (a
 * release: scripts/ next to it) */
static const char *script_dir(void) {
    static char dir[1024];
    char probe[1100];

    if (getenv("HG2_SCRIPTS") != NULL) {
        return getenv("HG2_SCRIPTS");
    }
    snprintf(probe, sizeof(probe), "%s/game.fs", HG2_SCRIPT_DIR);
    if (HG2_SCRIPT_DIR[0] != 0 && SDL_GetPathInfo(probe, NULL)) {
        return HG2_SCRIPT_DIR;
    }
    snprintf(dir, sizeof(dir), "%sscripts", SDL_GetBasePath() != NULL ? SDL_GetBasePath() : "./");
    return dir;
}

static int load_scripts(Forth *f) {
    const char *dir = script_dir();
    char path[1024];

    if (forth_prelude(f) != 0) {   /* (the language's rest: ClankForth's, built in) */
        return 0;
    }
    snprintf(path, sizeof(path), "%s/base.fs", dir);   /* (OpenHuey's own words for every script) */
    if (forth_include(f, path) != 0) {
        return 0;
    }
    forth_add_root(f, dir);   /* where USING: finds vocabularies */
    snprintf(path, sizeof(path), "%s/game.fs", dir);
    if (forth_include(f, path) != 0) {
        return 0;
    }
    mods_load_scripts(f, dir);   /* (a mod's failing is said, the game goes on) */
    return 1;
}

/* the room's lights for an actor, and its shadows: from its two lights with the most of the light
 * on it, each as dark as its share. The shares ease from frame to frame (SHARE_EASE), so walking
 * from one light to the next one shadow fades as the other comes - not one put out and another
 * cast at once where the brightest changes, or where a nav triangle's lights do */
#define SHADOWS_PER_ACTOR 2
#define SHADOWS_DRAWN 3    /* (one fading out as two are wanted) */
static int sBetween;   /* the picture drawn is one between two ticks (draw_between): nothing eased on */
#define SHARE_EASE 0.15f   /* (of the way to the new share each frame: most of it in half a second) */
#define SHARE_LEAST 0.04f  /* (less: no shadow) */
#define SHOWN_STEP 0.05f   /* (a shadow's darkness changes at most this a frame: a fade, never a jump) */

/* (a light whose shadows reach under 1 casts none: Shadow_Draw) */
static int casts_shadows(const RoomLight *l) { return l->shadow >= 1.0f; }

/* a light's brightness at a point, as room_lights_at weighs it (0: none there) */
static float light_score(const Room *r, int i, Vec3 at, uint32_t mask) {
    const RoomLight *l = &r->lights[i];
    float score = (0.3f * l->color.x + 0.6f * l->color.y + 0.1f * l->color.z) * l->intensity, d;

    if (!(mask >> i & 1)) {
        return 0.0f;
    }
    if (l->range > 0.0f) {
        d = vec3_len(vec3_sub(at, l->pos));
        score = d < l->range ? score * (l->range - d) / l->range : 0.0f;
    }
    return fmaxf(score, 0.0f);
}

#define SHADOW_NEAREST 1.5f   /* (of the actor's radius) */

/* a shadow from light l (a view from it, fitted round the actor and reaching the floor beyond). By
 * a lamp the view is from further back the same way: the original's falls straight along the line
 * from the light to the body, however near it is (Shadow_Draw) */
static void cast_shadow(Actor *a, const RoomLight *l, Vec3 center, float radius, float strength) {
    Vec3 dir = vec3_sub(center, l->pos), up;
    float dist = vec3_len(dir);
    Mat4 proj, view, vp;
    int slot;

    if (!casts_shadows(l)) {
        return;
    }
    dir = dist > 0.01f ? vec3_scale(dir, 1.0f / dist) : vec3(0, -1, 0);
    dist = fmaxf(dist, radius * SHADOW_NEAREST);
    up = fabsf(dir.y) > 0.95f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    /* (all of the ball round it in the view, by the ball's edge as seen from the light, not its middle's
     * width: from a lamp near by the head, nearer the light, fell outside and its shadow was cut off) */
    proj = mat4_perspective(2.0f * asinf(fminf(radius * 1.25f / dist, 0.9f)), 1.0f, fmaxf(1.0f, dist - radius * 2.0f),
                            dist + radius * 6.0f + 200.0f);
    view = mat4_look(vec3_sub(center, vec3_scale(dir, dist)), dir, up);
    vp = mat4_mul(proj, view);
    slot = render_shadow_add(&vp, center, radius, strength, vec3(l->pos.x, l->pos.y + 5.0f, l->pos.z), l->shadow);
    if (slot >= 0 && !a->shadow_off) {
        render_shadow_mesh(&a->gpu, a->model.d, a->model.nd, a->textures, a->ntextures, a->parts_shown);
    }
}

static void light_actor(Engine *e, Actor *a) {
    const Room *r = &e->room;
    Vec3 center = actor_center(a);
    float radius = actor_radius(a), score[16] = {0}, wanted[16], total = 0.0f, base, lum, fall = 1.0f, h, cut, sum,
          casting = 0.0f;
    const RoomLight *l;
    int pick[SHADOWS_PER_ACTOR + 1], drawn[SHADOWS_DRAWN], tri, i, j, k, n = r->nlights < 16 ? r->nlights : 16;
    uint32_t mask;

    if (e->nstage > 0) {   /* (a stage: its lights, and no shadow map - there is nothing to fall on) */
        a->lights[0] = 0;
        a->lights[1] = e->nstage > 1 ? 1 : -1;
        a->lights[2] = e->nstage > 2 ? 2 : -1;
        a->shadow_room = 0;
        return;
    }
    room_lights_at(r, center, a->lights);
    tri = navmesh_find(&r->nav, center, 10.0f, &h);
    mask = tri >= 0 ? r->nav.tris[tri].lights : (r->nlights > 0 ? 1u : 0u);
    for (i = 0; i < n; i++) {
        score[i] = light_score(r, i, center, mask);
        total += score[i];
    }
    if (a->shadow_room != r->id + 1) {   /* (a new room, or new to it: the shares as they are) */
        for (i = 0; i < 16; i++) {
            a->shadow_share[i] = total > 0.0f && i < n ? score[i] / total : 0.0f;
        }
    } else {
        for (i = 0; i < 16; i++) {
            float want = total > 0.0f && i < n ? score[i] / total : 0.0f;

            a->shadow_share[i] += (want - a->shadow_share[i]) * (sBetween ? 0.0f : SHARE_EASE);
        }
    }
    /* of the lights that cast any (the others - a glow, a fill - take no shadow's place): the shares'
     * top two, and the next: the two wanted by how far each is above that third, so a light taking
     * over second place starts from nothing as the one it passes goes to nothing */
    for (k = 0; k <= SHADOWS_PER_ACTOR; k++) {
        pick[k] = -1;
        for (i = 0; i < n; i++) {
            int taken = !casts_shadows(&r->lights[i]), j;

            for (j = 0; j < k; j++) {
                taken |= pick[j] == i;
            }
            if (!taken && (pick[k] < 0 || a->shadow_share[i] > a->shadow_share[pick[k]])) {
                pick[k] = i;
            }
        }
    }
    for (i = 0; i < 16; i++) {
        wanted[i] = 0.0f;
        casting += i < n && casts_shadows(&r->lights[i]) ? a->shadow_share[i] : 0.0f;
    }
    cut = pick[SHADOWS_PER_ACTOR] >= 0 ? a->shadow_share[pick[SHADOWS_PER_ACTOR]] : 0.0f;
    for (sum = 0.0f, k = 0; k < SHADOWS_PER_ACTOR; k++) {
        sum += pick[k] >= 0 ? fmaxf(0.0f, a->shadow_share[pick[k]] - cut) : 0.0f;
    }
    if (pick[0] >= 0 && a->shadow_share[pick[0]] >= SHARE_LEAST && sum > 0.0f) {
        /* as dark as before from the brightest (a dim room's shadows lighter), times each one's part */
        l = &r->lights[pick[0]];
        if (l->range > 0.0f) {
            fall = fmaxf(0.0f, 1.0f - vec3_len(vec3_sub(center, l->pos)) / l->range);
        }
        lum = (0.3f * l->color.x + 0.6f * l->color.y + 0.1f * l->color.z) * l->intensity / 128.0f;
        base = gRender.shadow_strength * fminf(1.0f, fmaxf(0.6f, lum * fall * 4.0f)) *
               (e->extra.on ? fminf(1.0f, e->extra.scale) : 1.0f) *   /* (a scene's dimmed lights cast less) */
               fminf(1.0f, casting * 2.0f);   /* (and those that give less than half of the light on it) */
        for (k = 0; k < SHADOWS_PER_ACTOR; k++) {
            if (pick[k] >= 0) {   /* (two lights alike: each a little lighter than one alone) */
                wanted[pick[k]] = base * fminf(1.0f, fmaxf(0.0f, a->shadow_share[pick[k]] - cut) / sum * 1.5f);
            }
        }
    }
    for (i = 0; i < 16; i++) {
        if (a->shadow_room != r->id + 1) {
            a->shadow_shown[i] = wanted[i];
        } else {
            a->shadow_shown[i] += sBetween ? 0.0f : fmaxf(-SHOWN_STEP, fminf(SHOWN_STEP, wanted[i] - a->shadow_shown[i]));
        }
    }
    a->shadow_room = r->id + 1;
    /* drawn: the darkest few as they are shown */
    for (k = 0; k < SHADOWS_DRAWN; k++) {
        int best = -1;

        for (i = 0; i < n; i++) {
            if (a->shadow_shown[i] > 0.01f && (best < 0 || a->shadow_shown[i] > a->shadow_shown[best])) {
                best = i;
            }
        }
        if (best < 0) {
            break;
        }
        cast_shadow(a, &r->lights[best], center, radius, a->shadow_shown[best]);
        drawn[k] = best;
        a->shadow_shown[best] = -a->shadow_shown[best];   /* (taken: not again this frame) */
    }
    for (j = 0; j < k; j++) {
        a->shadow_shown[drawn[j]] = -a->shadow_shown[drawn[j]];
    }
}

/* the lights of the next lit draws: the actor's (or the fixed key light) */
/* a direction rotated by `angle` about a unit axis (Rodrigues) */
static Vec3 turn_about(Vec3 v, Vec3 axis, float angle) {
    float c = cosf(angle), s = sinf(angle);

    return vec3_add(vec3_add(vec3_scale(v, c), vec3_scale(vec3_cross(axis, v), s)),
                    vec3_scale(axis, vec3_dot(axis, v) * (1.0f - c)));
}

/* where the PS2 took a model's light directions from (light_setup: its root bone) */
static Vec3 light_root(const Actor *a) {
    int b;

    for (b = 0; b < a->model.nbones && a->model.bones[b].parent >= 0; b++) {
    }
    return b < a->model.nbones ? actor_bone(a, b) : actor_center(a);
}

/* the lights for the next lit draws: the room's (or a stage's) three of `idx`, the camera's
 * scripted ones, its ambient; `root` where the PS2's lighting takes their directions from */
static void lights_for(Engine *e, const int idx[3], Vec3 root) {
    DrawLight lights[3];
    Vec3 ambient = e->nstage > 0 ? e->stage_ambient : e->room.ambient;
    int n = 0, k;

    for (k = 0; k < 3; k++) {
        if (idx[k] >= 0) {
            const RoomLight *l = e->nstage > 0 ? &e->stage[idx[k]] : &e->room.lights[idx[k]];

            lights[n].pos = l->pos;
            lights[n].color = vec3_scale(l->color, l->intensity);
            lights[n].range = l->range;
            lights[n].fall = l->reach;
            n++;
        }
    }
    if (e->extra.on && e->nstage == 0) {   /* (Lights_Scripted: the camera's lights into slots 2, then 1) */
        Vec3 eye = e->camera.pos, fwd = camera_forward(&e->camera), up = vec3(0, 1, 0);
        int slot = 2;

        for (k = 0; k < n; k++) {
            lights[k].color = vec3_scale(lights[k].color, e->extra.scale);
        }
        for (; n < 3; n++) {
            lights[n].pos = eye;
            lights[n].color = vec3(0, 0, 0);
            lights[n].range = 0.0f;
            lights[n].fall = 0.0f;
        }
        ambient = vec3_add(ambient, e->extra.ambient);
        for (k = 0; k < 2; k++) {
            Vec3 d = vec3_scale(fwd, -1.0f), axis;

            if (!e->extra.cam[k].on) {
                continue;
            }
            axis = vec3_norm(vec3_cross(up, d));
            d = turn_about(d, axis, e->extra.cam[k].up);
            d = turn_about(d, up, e->extra.cam[k].about);
            lights[slot].pos = vec3_add(eye, vec3_scale(d, 100000.0f));   /* (a direction: far off, no falloff) */
            lights[slot].color = e->extra.cam[k].color;
            lights[slot].range = 0.0f;
            lights[slot].fall = 0.0f;   /* (Lights_Scripted: no falloff) */
            slot--;
        }
    }
    if (e->nstage > 0) {
        render_draw_lights(ambient, lights, n, root);
    } else {
        render_draw_lights(ambient, lights, e->room.nlights > 0 || e->extra.on ? n : -1, root);
    }
}

static void use_lights(Engine *e, const Actor *a) {
    lights_for(e, a->lights, light_root(a));
}

/* the characters again, mirrored in each reflecting quad's plane (Reflection_Draw: those on the
 * eye's side of it; drawn faded by its strength, without their contact shadows) */
/* the side panels of castle 2F's reflecting door and window (Reflection_SidePanels): by kind (the
 * door's, the window's), the one each side */
static const Vec3 kReflPanels[4][4] = {
    {{50.0f, 30.0f, -21.3043f}, {50.0f, 30.0f, -28.75f}, {50.0f, 1.25f, -21.3043f}, {50.0f, 1.25f, -28.75f}},
    {{31.3043f, 30.0f, -10.0f}, {38.75f, 30.0f, -10.0f}, {31.3043f, 1.5f, -10.0f}, {38.75f, 1.5f, -10.0f}},
    {{10.0f, 22.0f, 58.6957f}, {10.0f, 22.0f, 51.25f}, {10.0f, 0.0f, 58.6957f}, {10.0f, 0.0f, 51.25f}},
    {{-8.6957f, 22.0f, 70.0f}, {-1.25f, 22.0f, 70.0f}, {-8.6957f, 0.0f, 70.0f}, {-1.25f, 0.0f, 70.0f}},
};

/* the characters on the eye's side drawn mirrored (`mvp`), faded by k, only on quad q (unless
 * over the whole picture) */
static void reflect_into(Engine *e, const Mat4 *proj, const Mat4 *view, const Mat4 *vp, const Mat4 *mvp, Vec3 eye,
                         Vec3 n, float d, float side, float k, const Vec3 *q, int only) {
    int i;

    if (q != NULL) {
        render_reflect_begin(vp, q);
    }
    render_camera(proj, view, eye, e->camera.znear, e->camera.zfar);
    for (i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &e->actors[i];
        float alpha = a->alpha;
        int off = a->shadow_off;

        if (!actor_shown(a) || (vec3_dot(n, a->pos) - d) * side <= 0.0f || (only >= 0 && i != only)) {
            continue;
        }
        a->alpha = alpha * fminf(k, 1.0f);
        a->shadow_off = 1;
        use_lights(e, a);
        actor_draw(a, mvp);
        a->alpha = alpha;
        a->shadow_off = off;
    }
    render_camera(proj, view, e->camera.pos, e->camera.znear, e->camera.zfar);
    if (q != NULL) {
        render_reflect_end(vp, q);
    }
}

/* a point's screen x in the game's pixels (512 across); 0 if behind the eye */
static float screen_x(const Mat4 *vp, Vec3 p) {
    const float *m = vp->m;
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];

    return w > 0.0f ? 256.0f * (x / w + 1.0f) : 0.0f;
}

static int in_view(const Mat4 *vp, const Vec3 *q) {   /* (all four corners) */
    const float *m = vp->m;
    int k;

    for (k = 0; k < 4; k++) {
        float x = m[0] * q[k].x + m[4] * q[k].y + m[8] * q[k].z + m[12], y = m[1] * q[k].x + m[5] * q[k].y + m[9] * q[k].z + m[13];
        float z = m[2] * q[k].x + m[6] * q[k].y + m[10] * q[k].z + m[14], w = m[3] * q[k].x + m[7] * q[k].y + m[11] * q[k].z + m[15];

        if (x > w || x < -w || y > w || y < -w || z > w || z < -w) {
            return 0;
        }
    }
    return 1;
}

static void draw_reflections(Engine *e, const Mat4 *proj, const Mat4 *view, const Mat4 *vp) {
    int r;

    for (r = 0; r < 4; r++) {
        const Vec3 *q = e->refl[r].q;
        Vec3 n = vec3_norm(vec3_cross(vec3_sub(q[1], q[0]), vec3_sub(q[2], q[0])));
        float d = vec3_dot(n, q[0]), side = vec3_dot(n, e->camera.pos) - d, k = (float)e->refl[r].strength / 128.0f;
        Mat4 m = mat4_identity(), mvp;
        Vec3 eye;
        int c, w;

        if (e->refl[r].strength <= 0 || side == 0.0f) {
            continue;
        }
        for (c = 0; c < 3; c++) {   /* p' = p - 2 (n.p - d) n */
            const float nc[3] = {n.x, n.y, n.z};

            for (w = 0; w < 3; w++) {
                m.m[c * 4 + w] -= 2.0f * nc[w] * nc[c];
            }
            m.m[12 + c] = 2.0f * d * nc[c];
        }
        mvp = mat4_mul(*vp, m);
        eye = vec3_sub(e->camera.pos, vec3_scale(n, 2.0f * side));
        reflect_into(e, proj, view, vp, &mvp, eye, n, d, side, k, e->refl[r].screen ? NULL : q, e->refl[r].only);
        if (e->refl[r].panels != 0 && !e->refl[r].screen) {
            /* the panels: the reflection again at half, moved by the quad's width on screen */
            float dx = (float)((int)(screen_x(vp, q[1]) * 16.0f) - (int)(screen_x(vp, q[0]) * 16.0f)) / 16.0f;
            int s;

            for (s = 0; s < 2 && dx != 0.0f; s++) {
                float sx = s == 0 ? dx : -dx, t = sx / 256.0f;   /* (in clip x, times w) */
                const Vec3 *p = kReflPanels[(e->refl[r].panels == 2 ? 0 : 2) + (sx < 0.0f ? 0 : 1)];
                Mat4 moved = mvp;

                if (!in_view(vp, p)) {
                    continue;
                }
                for (c = 0; c < 4; c++) {   /* (row 0 += t x row 3) */
                    moved.m[c * 4] += t * moved.m[c * 4 + 3];
                }
                reflect_into(e, proj, view, vp, &moved, eye, n, d, side, k * 0.5f, p, e->refl[r].only);
            }
        }
    }
}

/* how far a character has faded going out through a doorway (Character_RegionFade): in an
 * exit's area, by how far past its middle toward the outside it stands - none on the room's side
 * of the middle, all at the area's outer edge (its depth along the exit's way through) */
float doorway_faded(const Engine *e, const Actor *a) {
    int exit;

    if (!a->doorway_fade || e->room.id < 0 || e->room.id >= WORLD_ROOMS) {
        return 0.0f;
    }
    for (exit = 0; exit < ROOM_EXITS; exit++) {
        int area = e->world.exits[e->room.id][exit].camera & 0xFFFF;
        Vec3 out, in, way, c0, c1, c2, edge, middle;
        float half, past;

        if (area == 0xFFFF || !area_inside(&e->room, area, a->pos)) {
            continue;
        }
        if (exit_spot(&e->room, &e->world, exit, 0, &out) < 0 || exit_spot(&e->room, &e->world, exit, 1, &in) < 0 ||
            !area_corner(&e->room, area, 0, &c0) || !area_corner(&e->room, area, 1, &c1) ||
            !area_corner(&e->room, area, 2, &c2) || !area_middle(&e->room, area, &middle)) {
            continue;
        }
        way = vec3_norm(vec3(in.x - out.x, 0.0f, in.z - out.z));   /* (from outside in) */
        edge = vec3(c1.x - c0.x, 0.0f, c1.z - c0.z);               /* (the area's side along the way) */
        if (fabsf(vec3_dot(way, vec3_norm(edge))) < 0.70710677f) {
            edge = vec3(c1.x - c2.x, 0.0f, c1.z - c2.z);
        }
        half = 0.5f * vec3_len(edge);
        edge = vec3_norm(edge);
        if (vec3_dot(way, edge) < 0.0f) {
            edge = vec3_scale(edge, -1.0f);
        }
        past = vec3_dot(vec3_sub(middle, a->pos), edge);   /* (how far outward of the middle) */
        return half > 0.0f ? fminf(fmaxf(past / half, 0.0f), 1.0f) : 0.0f;
    }
    return 0.0f;
}

/* a mod's props in the room being played (or held in none): each lit by the room's lights about
 * its middle, as a character is */
static void draw_props(Engine *e, const Mat4 *vp) {
    static const uint32_t kAll[8] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    int i;

    for (i = 0; i < MAX_PROPS; i++) {
        Prop *p = props_get(i);
        int idx[3] = {-1, -1, -1};
        Vec3 c;
        Mat4 place;

        if (p == NULL || !p->shown || (p->room >= 0 && p->room != e->room.id)) {
            continue;
        }
        c = props_center(p);
        if (e->nstage > 0) {
            idx[0] = 0;
            idx[1] = e->nstage > 1 ? 1 : -1;
            idx[2] = e->nstage > 2 ? 2 : -1;
        } else {
            room_lights_at(&e->room, c, idx);
        }
        lights_for(e, idx, c);
        place = props_matrix(p);
        render_mesh_at(vp, &place, &p->gpu, p->d, p->nd, p->tex, p->ntex, kAll);
    }
}

static void draw_actor(Engine *e, Actor *a, const Mat4 *vp) {
    float alpha = a->alpha, faded = doorway_faded(e, a);

    a->alpha = alpha * (1.0f - faded);
    use_lights(e, a);
    actor_draw(a, vp);
    a->alpha = alpha;
}

/* the original's renderer layers: drawn in order (Renderer_AddPacket's 53) */
#define LAST_LAYER 53
static int actor_layer(const Actor *a) {
    return a->layer == 0 ? 0xA : a->layer < 0 ? 1 : a->layer >= LAST_LAYER ? LAST_LAYER - 1 : a->layer;
}

/* drawn in a layer after the room's fog (Fog_Draw: 9 when drawn early, else $21) */
static int fog_after(int layer) {
    return gRoomLook.has_fog && layer > (gRoomLook.fog_early ? 9 : 0x21);
}

/* the frame's blockers of the lights: the room's scripts' this tick, then the open doors' in view
 * (Door_Draw's door_portal) - for the characters' shadows (render_blockers) */
static void use_blockers(Engine *e, const RoomView *v) {
    float q[ROOM_MAX_BLOCKERS * 18];
    RoomBlocker b[ROOM_MAX_BLOCKERS];
    int n = e->nblockers, i, k;

    memcpy(b, e->blockers, sizeof(RoomBlocker) * (size_t)n);
    n = room_door_blockers(&e->room, v, b, n, ROOM_MAX_BLOCKERS);
    for (i = 0; i < n; i++) {
        const Vec3 *p[6] = {&b[i].q[0], &b[i].q[1], &b[i].q[2], &b[i].q[3], &b[i].facing, &b[i].top};

        for (k = 0; k < 6; k++) {
            q[i * 18 + k * 3] = p[k]->x;
            q[i * 18 + k * 3 + 1] = p[k]->y;
            q[i * 18 + k * 3 + 2] = p[k]->z;
        }
    }
    render_blockers(q, n);
}

/* layer 6, the original's shadow buffer: the open doors' shadows (DoorShadow_Draw) - each box's
 * sides facing the eye, shading from the door's strength to nothing - taken off the room drawn so
 * far (the characters come after). With the characters' shadows (gfx.shadow-maps) */
static void draw_door_shades(Engine *e, const RoomView *v) {
    static const int kSides[4][4] = {{0, 1, 4, 5}, {1, 3, 5, 7}, {3, 2, 7, 6}, {2, 0, 6, 4}};
    RoomShade s[ROOM_MAX_SHADES];
    int n, i, k, j;

    if (!gRender.shadow_maps || e->nstage > 0 || (n = room_door_shades(&e->room, v, s, ROOM_MAX_SHADES)) == 0 ||
        !render_shade_begin()) {
        return;
    }
    for (i = 0; i < n; i++) {
        for (k = 0; k < 4; k++) {
            Vec3 p[4];

            for (j = 0; j < 4; j++) {
                p[j] = s[i].p[kSides[k][j]];
            }
            /* (the PS2 draws the sides wound one way on the screen: those facing the eye) */
            if (vec3_dot(vec3_cross(vec3_sub(p[1], p[0]), vec3_sub(p[2], p[0])), vec3_sub(v->eye, p[0])) > 0.0f) {
                render_shade_quad(&v->vp, p, s[i].alpha);
            }
        }
    }
    render_shade_end();
}

/* layer `layer`: the room's draws in it, then the characters' ($1C, drawn softened, apart), then
 * the effects' (their drawers' layer: most $19 - so before the fog's pass at $21 and under what
 * the later layers draw, as the original's packets go out layer by layer) */
static void draw_layer(Engine *e, const Mat4 *vp, const Mat4 *view, int layer) {
    int i;

    render_fog_after(fog_after(layer));
    if (layer == 0 && gRenderFree) {
        sky_draw(&e->room, vp, e->camera.pos);
        room_draw_veils(&e->room, vp, e->camera.pos);
        render_fog_after(fog_after(layer));
    }
    if (layer != 1 || !(gRoomWay & ROOM_LATE)) {
        room_draw_layer(&e->room, vp, layer);
    }
    if (layer == 0x18 && (gRoomWay & ROOM_LATE)) {   /* (the last before what is seen through) */
        render_fog_after(fog_after(1));
        room_draw_layer(&e->room, vp, 1);
        render_fog_after(fog_after(layer));
    }
    for (i = 0; i < MAX_ACTORS; i++) {
        if (e->actors[i].used && actor_layer(&e->actors[i]) == layer && layer != 0x1C) {
            draw_actor(e, &e->actors[i], vp);
        }
    }
    sprites_draw_layer(vp, view, layer, LAST_LAYER - 1);
}

/* ---- 60 pictures a second (--smooth; EXPERIMENTAL): the game's own frame is 1/30 s and
 * stays so - a tick's picture is drawn half a tick late, and before it one half way from the last
 * tick's: the view and the models between where they were and where they are. Not across a cut or
 * where something is put elsewhere at once. The effects' sprites, the doors and the 2D stay as the
 * tick left them ---- */
static long sKept;             /* the tick kept (e->ticks) */
static Camera sView[2];        /* the view at the last two ticks */
static float sViewMoved[2];    /* how far it went and turned in the tick before */
static int sViewSteady;        /* it went from the one to the other */
#define CUT_FAR 6.0f           /* (room units in a tick: always a move if less) */
#define CUT_TURN 0.07f         /* (radians) */
#define CUT_MORE 3.0f          /* (and if no more than this times the tick before's) */

static float turned(float from, float to) { return remainderf(to - from, 6.2831853f); }

/* a tick's end: the view and the poses kept (the poses made here, once a tick) */
static void keep_tick(Engine *e) {
    const Camera *c = &e->camera;
    float far, turn;
    int i;

    sView[0] = sView[1];
    sView[1] = *c;
    far = vec3_len(vec3_sub(c->pos, sView[0].pos));
    turn = fabsf(turned(sView[0].yaw, c->yaw)) + fabsf(turned(sView[0].pitch, c->pitch)) +
           fabsf(turned(sView[0].roll, c->roll)) + fabsf(c->fov - sView[0].fov);
    sViewSteady = e->free_view == 2 ||   /* (its scripts say so) */
                  (sKept != 0 && c->up == sView[0].up && far <= fmaxf(CUT_FAR, sViewMoved[0] * CUT_MORE) &&
                  turn <= fmaxf(CUT_TURN, sViewMoved[1] * CUT_MORE));
    sViewMoved[0] = sViewSteady ? far : 0.0f;
    sViewMoved[1] = sViewSteady ? turn : 0.0f;
    sKept++;
    for (i = 0; i < MAX_ACTORS; i++) {
        if (actor_shown(&e->actors[i])) {
            actor_prepare(&e->actors[i]);
            actor_pose_keep(&e->actors[i], sKept);
        }
    }
}


/* (sSmooth) a picture is done sooner or later in its turn, and on a screen of 120 a second that made
 * it one turn early or late: 8 or 25 ms, not 17. So it is held till 4 ms before its time, and the
 * screen takes it at the same turn each time */
static Uint64 sShownAt;    /* the last picture's swap returned */
static int sHold;
#define HOLD_EARLY 4100000u

static void hold_picture(void) {
    static Uint64 from, waited;
    static int shown, slow;
    const Uint64 half = 500000000u / TICKS_PER_SECOND;
    Uint64 now = SDL_GetTicksNS();

    if (!sHold) {
        return;
    }
    if (now < sShownAt + half - HOLD_EARLY) {
        SDL_DelayPrecise(sShownAt + half - HOLD_EARLY - now);
        waited++;
    }
    shown++;
    if (now - from >= SDL_NS_PER_SECOND) {   /* (a screen whose turns don't fit 60, or too much to draw: not held) */
        slow = from != 0 && now - from < 1500000000u && waited > 0 && shown < 55 ? slow + 1 : 0;
        if (slow >= 3) {
            sHold = 0;
            fprintf(stderr, "openhuey: pictures no longer held for the screen\n");
        }
        from = now;
        shown = 0;
        waited = 0;
    }
}

/* the picture check: a phone's GPU has lost the whole solid part of a room from some cameras - the
 * characters and what is seen through left on the bare background - with no error said. So a few
 * pictures after the view cuts, places where the room's solid triangles are drawn are read back from
 * the scene (asked for, and taken pictures later: nothing waits for them). Half still bare (the clear's own
 * alpha there: post.h PROBE_EMPTY): the room is lost. The log then has the view, one picture read at each step of its drawing - where
 * in it the room goes - and the other ways of drawing the room (gRoomWay) are tried in turn till it
 * is seen; the one that did it is kept. The tour of the scenes (scripts/scenetour.fs) asks for a
 * check of each shot itself */
#define CHECK_ACROSS 6
#define CHECK_DOWN 4
#define CHECK_A_PICTURE 3
#define CHECKS_SAID 150
#define TRACES 10
#define HOPELESS 4
static const struct { int way; const char *name; } kWays[] = {
    {0, "normal"},
    {ROOM_SPLIT, "split"},
    {ROOM_LATE, "late"},
    {ROOM_CUT, "cut"},
    {ROOM_PLAIN | ROOM_CUT, "plain+cut"},
    {ROOM_PLAIN | ROOM_CUT | ROOM_LATE | ROOM_SPLIT, "plain+cut+late+split"},
};
#define WAYS (int)(sizeof(kWays) / sizeof(kWays[0]))
#define WAY_PLAIN 4

/* the way to begin with: on OpenGL ES the plain program, whatever is seen - on a Mali-G720 the mesh
 * program's rooms went at some views (normal, split, late and cut alike), its never */
static int first_way(void) { return gl_es() ? WAY_PLAIN : 0; }

static struct {
    float at[CHECK_ACROSS * CHECK_DOWN * 2];
    int n, next;       /* the places found; the next to look at */
    int wait;          /* pictures till asked for (0: now; -1 not), */
    int taking;        /* ... and till taken */
    int way, tried;    /* the way in use; how many have been for this view */
    int hopeless;      /* views none of them did it for (HOPELESS: no more tried) */
    int state;         /* for the tour: CHECK_* */
    int said, traces;
    int tracing, every, stage_n;
    char stages[400];
} sCheck = {.wait = -1};
enum { CHECK_BUSY, CHECK_SEEN, CHECK_LOST, CHECK_NOTHING, CHECK_MENDED };

static struct { int views, lost, mended, nothing, by[WAYS]; } sTour;   /* (scripts/scenetour.fs) */

/* (a picture being traced) how many places are empty now, said of this step of the drawing */
static void trace_step(const char *what, int k) {
    size_t len = strlen(sCheck.stages);

    if (sCheck.tracing) {
        snprintf(sCheck.stages + len, sizeof(sCheck.stages) - len, " %s%X:%d", what, (unsigned)k, post_probe(sCheck.at, sCheck.n));
    }
}
static void trace_draw(int i) {   /* (a room is hundreds of draws: a dozen of them looked at) */
    if (sCheck.stage_n++ % sCheck.every == 0) {
        trace_step("d", i);
    }
}

static void check_ask(Engine *e, const RoomView *v) {
    int n = sCheck.next == 0 ? 0 : sCheck.n, i = sCheck.next, end = i + CHECK_A_PICTURE;

    for (; i < end && i < CHECK_ACROSS * CHECK_DOWN; i++) {   /* (a few a picture: the room's every triangle is gone through) */
        float x = ((float)(i % CHECK_ACROSS) + 0.5f) / CHECK_ACROSS, y = ((float)(i / CHECK_ACROSS) + 0.5f) / CHECK_DOWN;

        if (room_solid_at(&e->room, v, x * 2.0f - 1.0f, y * 2.0f - 1.0f) >= 1) {
            sCheck.at[n * 2] = x;
            sCheck.at[n * 2 + 1] = y;
            n++;
        }
    }
    sCheck.n = n;
    sCheck.next = i < CHECK_ACROSS * CHECK_DOWN ? i : 0;
    if (sCheck.next != 0) {
        sCheck.wait = 0;
        return;
    }
    if (n < 6) {   /* (little of the room there to see) */
        sCheck.state = CHECK_NOTHING;
        return;
    }
    post_probe_ask(sCheck.at, n);
    sCheck.taking = 3;
}

static void check_take(Engine *e) {
    int empty, n = post_probe_take(&empty), say = sCheck.said < CHECKS_SAID;

    if (n == 0) {
        sCheck.state = CHECK_NOTHING;
        return;
    }
    if (empty * 2 < n) {
        if (sCheck.tried > 0 && say) {
            fprintf(stderr, "check: room %03X seen again, way %s (%d of %d empty)\n", (unsigned)e->room.id, kWays[sCheck.way].name, empty, n);
        } else if (say && (sCheck.said < 12 || sCheck.said % 10 == 0)) {
            fprintf(stderr, "check: room %03X seen, way %s, %d of %d empty, scene %d frame %d, %d triangles\n", (unsigned)e->room.id,
                    kWays[sCheck.way].name, empty, n, cutscene_active(), cutscene_frame(), gRenderKept);
        }
        sCheck.said++;
        sCheck.state = sCheck.tried > 0 ? CHECK_MENDED : CHECK_SEEN;
        sCheck.tried = 0;
        return;
    }
    if (say) {
        fprintf(stderr, "check: room %03X LOST (%d of %d empty), way %s, scene %d frame %d, eye %.1f %.1f %.1f yaw %.3f pitch %.3f roll %.2f "
                "fov %.2f, near %g far %g, %d triangles, %d draws, fog %d early %d, dof %d, samples %d, gl error %X\n",
                (unsigned)e->room.id, empty, n, kWays[sCheck.way].name, cutscene_active(), cutscene_frame(), e->camera.pos.x,
                e->camera.pos.y, e->camera.pos.z, e->camera.yaw, e->camera.pitch, e->camera.roll, e->camera.fov, e->camera.znear,
                e->camera.zfar, gRenderKept, e->room.mesh.nd, gRoomLook.has_fog, gRoomLook.fog_early, gRoomLook.has_dof,
                post_samples(), render_gl_error());
    }
    sCheck.said++;
    if (sCheck.traces < TRACES && sCheck.tried == 0) {
        sCheck.traces++;
        sCheck.tracing = 1;   /* (the next picture) */
    }
    sCheck.tried++;
    if (sCheck.hopeless >= HOPELESS || sCheck.tried >= WAYS) {
        if (sCheck.hopeless < HOPELESS) {
            fprintf(stderr, "check: no way of drawing it shows the room\n");
            sCheck.hopeless++;
        }
        sCheck.way = first_way();
        sCheck.state = CHECK_LOST;
        sCheck.tried = 0;
    } else {
        sCheck.way = (sCheck.way + 1) % WAYS;
        sCheck.wait = 3;
    }
}

static void check_picture(Engine *e, const RoomView *v) {
    static Vec3 last;
    static float yaw;

    if (sCheck.tracing) {
        gRenderTrace = NULL;
        sCheck.tracing = 0;
        fprintf(stderr, "check: traced, places empty after each step:%s\n", sCheck.stages);
    }
    if (vec3_len(vec3_sub(e->camera.pos, last)) > 40.0f || fabsf(turned(yaw, e->camera.yaw)) > 0.5f) {
        sCheck.wait = 3;
        sCheck.taking = sCheck.tried = sCheck.next = 0;
        sCheck.state = CHECK_BUSY;
    }
    last = e->camera.pos;
    yaw = e->camera.yaw;
    if (sCheck.taking > 0) {
        if (--sCheck.taking == 0) {
            check_take(e);
        }
    } else if (sCheck.wait >= 0 && --sCheck.wait < 0) {
        if (e->room.id < 0 || e->black_frame) {
            sCheck.wait = 0;
        } else {
            check_ask(e, v);
        }
    }
    gRoomWay = kWays[sCheck.way].way;
}

/* the skip button's scene still on a second after the tap (its script didn't take it): its movie is
 * closed under it, or without one it is put at its end, which ends any scene as if played out */
static void scene_skip(Engine *e) {
    static int left;

    if (!cutscene_active()) {
        left = 0;
        return;
    }
    if (e->input.pressed[SDL_SCANCODE_F13]) {
        left = left > 0 ? left : TICKS_PER_SECOND;
        fprintf(stderr, "skip: tapped at frame %d\n", cutscene_frame());
    }
    if (left > 0 && --left == 0) {
        fprintf(stderr, "skip: the scene ended from outside\n");
        movie_close();
        cutscene_set_frame(cutscene_length());
    }
}

/* ( -- ) this view checked now; ( -- state ) how that went: CHECK_* */
static void p_check_view(Forth *f, Word *w) {
    (void)f; (void)w;
    sCheck.wait = 3;
    sCheck.taking = sCheck.tried = sCheck.next = sCheck.state = sCheck.way = 0;   /* (the normal way first, each time) */
    sCheck.hopeless = sTour.lost > 8 && sTour.mended == 0 ? HOPELESS : 0;   /* (the ways tried in vain long enough) */
}
static void p_check_state(Forth *f, Word *w) { (void)w; forth_push(f, sCheck.state); }
static void p_scene_length(Forth *f, Word *w) { (void)w; forth_push(f, cutscene_length()); }

/* ( addr len shot -- ) (the tour) the view checked, of that scene's shot, counted and shown */
static void p_check_tally(Forth *f, Word *w) {
    int shot = (int)forth_pop(f), n = (int)forth_pop(f);
    const char *name = (const char *)forth_pop(f);

    (void)w;
    sTour.views++;
    if (sCheck.state == CHECK_LOST || sCheck.state == CHECK_MENDED) {
        sTour.lost++;
        sTour.mended += sCheck.state == CHECK_MENDED;
        sTour.by[sCheck.way] += sCheck.state == CHECK_MENDED;
        fprintf(stderr, "tour: room %03X %.*s shot %d frame %d LOST, %s\n", (unsigned)gEngine.room.id, n, name, shot, cutscene_frame(),
                sCheck.state == CHECK_MENDED ? kWays[sCheck.way].name : "no way shows it");
    } else {
        sTour.nothing += sCheck.state != CHECK_SEEN;
    }
    snprintf(gEngine.hud, sizeof(gEngine.hud), "Checking cutscenes: room %03X %.*s shot %d - %d checked, %d lost, %d mended", (unsigned)gEngine.room.id, n, name,
             shot, sTour.views, sTour.lost, sTour.mended);
}

/* the way the tour found best, kept for the next plays: its number in the user folder's room-way */
static void way_path(char *path, size_t size) { snprintf(path, size, "%sroom-way", disc_user_dir()); }
static void way_read(void) {
    char path[1024];
    FILE *fp;
    int k = 0;

    sCheck.way = first_way();
    way_path(path, sizeof(path));
    fp = fopen(path, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%d", &k) == 1 && k >= 0 && k < WAYS) {
            sCheck.way = k;
            fprintf(stderr, "check: rooms drawn the way the tour kept: %s\n", kWays[k].name);
        }
        fclose(fp);
    }
}

/* ( -- ) the tour over */
static void p_check_total(Forth *f, Word *w) {
    char path[1024];
    FILE *fp;
    int k, best = first_way();

    (void)f; (void)w;
    fprintf(stderr, "tour: OVER: %d views, %d lost, %d mended, %d with too little room to tell; by way:", sTour.views, sTour.lost, sTour.mended,
            sTour.nothing);
    for (k = 0; k < WAYS; k++) {
        fprintf(stderr, " %s %d", kWays[k].name, sTour.by[k]);
        best = sTour.by[k] > sTour.by[best] ? k : best;
    }
    fprintf(stderr, "\n");
    way_path(path, sizeof(path));
    fp = fopen(path, "w");
    if (fp != NULL) {
        fprintf(fp, "%d\n", best);
        fclose(fp);
    }
    sCheck.way = best;
    snprintf(gEngine.hud, sizeof(gEngine.hud), "DONE: %d checked, %d lost, %d mended. Close the game, then save the log.", sTour.views, sTour.lost, sTour.mended);
}

static void draw(Engine *e) {
    Mat4 proj, view, vp;
    RoomView rv = {0};
    const float zfar = e->camera.zfar;
    int i, layer;

    platform_size(&e->width, &e->height);
    render_shadows_begin();
    for (i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &e->actors[i];

        a->lights[0] = a->lights[1] = a->lights[2] = -1;
        if (actor_shown(a)) {
            if (!sSmooth) {
                actor_prepare(a);
            } else {
                actor_pose_between(a, sBetween ? 0.5f : 1.0f);
            }
            light_actor(e, a);
        }
    }
    render_shadows_end();
    render_begin(e->width, e->height, e->clear);
    gRenderFree = e->free_view != 0;
    if (gRenderFree) {   /* (as far as the sky, for this picture: the game's shots end at 2000) */
        e->camera.zfar = SKY_FAR;
    }
    proj = engine_proj(e);
    render_zoom(engine_zoom(e));
    view = camera_view(&e->camera);
    vp = mat4_mul(proj, view);
    render_camera(&proj, &view, e->camera.pos, e->camera.znear, e->camera.zfar);
    render_blockers(NULL, 0);
    if (e->alone > 0) {   /* (one model on the background, nothing else: the extras' model gallery) */
        if (e->alone - 1 < MAX_ACTORS && e->actors[e->alone - 1].used) {
            draw_actor(e, &e->actors[e->alone - 1], &vp);
        }
        goto the_2d;
    }
    room_draw_begin(&e->room, e->camera.pos, camera_forward(&e->camera));
    gRenderKept = 0;
    rv = room_view(&proj, &view, e->camera.pos, e->camera.znear, e->camera.zfar, engine_zoom(e));
    use_blockers(e, &rv);
    if (sCheck.tracing) {
        const int nd = e->room.mesh.nd;

        sCheck.stages[0] = 0;
        sCheck.stage_n = 0;
        sCheck.every = nd > 12 ? nd / 12 : 1;
        gRenderTrace = trace_draw;
    }
    for (layer = 0; layer < 0x1E; layer++) {   /* the room's layers and the characters' in order */
        draw_layer(e, &vp, &view, layer);
        if (layer == 1 && (gRoomWay & ROOM_SPLIT)) {
            post_split();
        }
        if (layer == 1 || layer == 9 || layer == 0xA || layer == 0x18 || layer == 0x19) {
            trace_step("layer ", layer);
        }
    }
    draw_reflections(e, &proj, &view, &vp);
    trace_step("reflections ", 0);
    for (layer = 0x1E; layer < LAST_LAYER; layer++) {   /* (the later layers: in front of a reflection over everything) */
        draw_layer(e, &vp, &view, layer);
    }
    /* (what is drawn into other buffers only now, the scene's done: see post_shade_begin) */
    for (i = 0; i < MAX_ACTORS && !(e->actors[i].used && e->actors[i].layer == 0x1C); i++) {
    }
    if (i < MAX_ACTORS && post_soft_begin()) {   /* layer $1C: drawn softened (at half size) */
        for (i = 0; i < MAX_ACTORS; i++) {
            if (e->actors[i].used && e->actors[i].layer == 0x1C) {
                int off = e->actors[i].shadow_off;

                e->actors[i].shadow_off = 1;   /* (its shadow stays in the scene: not softened) */
                draw_actor(e, &e->actors[i], &vp);
                e->actors[i].shadow_off = off;
            }
        }
        post_soft_end();
    }
    render_fog_after(0);
    things_draw(e->room.id, &vp);   /* the things lying about (their sprites written for the next) */
    draw_props(e, &vp);   /* a mod's own models (props.h) */
    draw_door_shades(e, &rv);
    if (sprites_glowing() && post_glow_begin()) {   /* the glow pass: the glowing ones again */
        sprites_draw_glow(&vp);
        post_glow_end();
    }
    if (post_shine_begin()) {   /* layer $14 again, for its shine */
        for (i = 0; i < MAX_ACTORS; i++) {
            if (e->actors[i].used && e->actors[i].layer == 0x14) {
                use_lights(e, &e->actors[i]);
                actor_draw(&e->actors[i], &vp);
            }
        }
        post_shine_end();
    }
    trace_step("scene ", 0);
the_2d:
    render_post();
    trace_step("post ", 0);
    if (e->alone <= 0) {
        check_picture(e, &rv);
    }
    engine_draw_2d(e);   /* scripts' 2D (on-draw hooks) */
    if (e->hud[0] != 0) {
        float scale = e->height >= 900 ? 3.0f : 2.0f;

        render_text(16, (float)e->height - render_line_height(scale) - 16, scale, 0xF0E8C0FF, e->hud, (int)strlen(e->hud));
    }
    render_end();
    if (e->screenshot[0] != 0 && !sBetween) {   /* (the game's picture: before the console goes over it) */
        if (render_screenshot(e->screenshot)) {
            forth_printf(e->forth, "saved %s\n", e->screenshot);
        } else {
            forth_printf(e->forth, "screenshot: can't write %s\n", e->screenshot);
        }
        e->screenshot[0] = 0;
    }
    console_draw(&e->console, e->width, e->height);
    touch_scene(!cutscene_active() ? SCENE_NONE : movie_status() == MOVIE_PLAYING && !movie_paused() ? SCENE_MOVIE : SCENE_ON);
    touch_draw(e->width, e->height);
    render_end();
    hold_picture();
    platform_swap();
    sShownAt = SDL_GetTicksNS();
    touch_shown();
    e->camera.zfar = zfar;
}

/* the game's Forth and its scripts (game.fs spawns the actors: the title first) */
/* the picture half way between the last tick and this one */
static void draw_between(Engine *e) {
    static Vec3 at[MAX_ACTORS];
    const Camera view = e->camera;
    const int black = e->black_frame;
    int i;

    if (sViewSteady) {
        e->camera.pos = vec3_scale(vec3_add(sView[0].pos, view.pos), 0.5f);
        e->camera.yaw = sView[0].yaw + 0.5f * turned(sView[0].yaw, view.yaw);
        e->camera.pitch = sView[0].pitch + 0.5f * turned(sView[0].pitch, view.pitch);
        e->camera.roll = sView[0].roll + 0.5f * turned(sView[0].roll, view.roll);
        e->camera.fov = 0.5f * (sView[0].fov + view.fov);
    }
    for (i = 0; i < MAX_ACTORS; i++) {   /* (its contact shadow with it) */
        Actor *a = &e->actors[i];

        at[i] = a->pos;
        if (a->used && a->pose_steady && a->pose_tick == sKept + 1) {
            a->pos = vec3_scale(vec3_add(a->pose_pos[0], a->pose_pos[1]), 0.5f);
        }
    }
    sBetween = 1;
    post_between(1);
    draw(e);
    post_between(0);
    sBetween = 0;
    e->camera = view;
    e->black_frame = black;
    for (i = 0; i < MAX_ACTORS; i++) {
        e->actors[i].pos = at[i];
    }
}

static void start_scripts(Engine *e, int hidden) {
    e->forth = forth_new(16 << 20);   /* (the converted event scripts take most) */
    forth_set_output(e->forth, console_output, &e->console);
    bind_engine(e->forth);
    bind_state(e->forth);
    bind_hactor(e->forth);
    bind_mods(e->forth);
    forth_report_crashes(e->forth);   /* (a crash names the Forth words running) */
    bind_update(e->forth);
    forth_set_effect(e->forth, forth_prim(e->forth, "exit-status", p_exit_status), "( n -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-menu", p_touch_menu), "( bits -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-near", p_touch_near), "( what -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-can", p_touch_can), "( bits -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-shows?", p_touch_shows), "( key -- flag )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-look", p_touch_look), "( F: -- dx dy )");
    forth_set_effect(e->forth, forth_prim(e->forth, "touch-forget", p_touch_forget), "( -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "check-view", p_check_view), "( -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "check-state", p_check_state), "( -- n )");
    forth_set_effect(e->forth, forth_prim(e->forth, "check-tally", p_check_tally), "( addr len shot -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "check-total", p_check_total), "( -- )");
    forth_set_effect(e->forth, forth_prim(e->forth, "cutscene-length", p_scene_length), "( -- frames )");
    forth_set_effect(e->forth, forth_prim(e->forth, "error-count", p_error_count), "( -- n )");
    forth_constant(e->forth, "hidden?", hidden ? -1 : 0);   /* (no window: tests, screenshots - no title, a new game at once; --title: the title even so) */
    forth_constant(e->forth, "full-tests?", sFullTests ? -1 : 0);   /* (a full test run: the long tests too) */
    if (!load_scripts(e->forth)) {
        fprintf(stderr, "openhuey: the scripts didn't load (see above); the console is open\n");
        e->console.open = 1;
    }
}

/* a fresh game (`soft-reset`: the game over's return to the title, as the original makes its
 * title scene anew): everything the scripts made let go - the actors and their models, the
 * room, the effects and particles, the 2D, sounds, music, movie; the progress cleared but for its unlocks - and the scripts
 * started again */
static void soft_reset(Engine *e, int hidden) {
    int i;

    fprintf(stderr, "openhuey: a fresh game\n");
    hactor_reset();
    post_trail_off();   /* (the renderer made anew: no frame blend) */
    for (i = 0; i < MAX_ACTORS; i++) {
        if (e->actors[i].used) {
            actor_free(&e->actors[i]);
        }
    }
    room_free(&e->room);
    e->room.id = -1;
    particles_free_all();   /* (before the sprites: each system lets go of its own batches) */
    sprites_free_all();
    bind_engine_reset();
    progress_clear();   /* (the unlocks kept) */
    world_rebuild_exits(&e->world);   /* (Rooms_SetState with no save: no door closed off, the exits anew) */
    things_clear();
    props_clear();   /* (a mod's props: its scripts load them again) */
    e->nhooks = e->ndraw_hooks = 0;
    e->nstage = 0;
    memset(&e->extra, 0, sizeof(e->extra));
    e->hud[0] = 0;
    e->paused = 0;
    e->still = 0;
    e->clear = vec3(0, 0, 0);
    memset(e->held, 0, sizeof(e->held));
    e->camera = (Camera){vec3(0, 0, 0), 0, 0, 1.0f, 5.0f, 20000.0f, 1.0f, 0.0f};
    forth_free(e->forth);
    start_scripts(e, hidden);
}

int main(int argc, char **argv) {
    static const bool kNoKeys[SDL_SCANCODE_COUNT];
    Engine *e = &gEngine;
    Options opt;
    Uint64 last;
    Sint64 lag = 0;
    int typing = 0;   /* SDL's text input on (the console open) */
    const Sint64 tick_ns = 1000000000ll / TICKS_PER_SECOND;
    Sint64 early = 0;     /* (sSmooth) how much before its time a picture may be begun */
    long frame = 0;
    int fullscreen = 0;   /* (the window as it is) */
    int whole = 0;        /* (sSmooth) the tick's own picture still to draw */
    int i;

    if (!parse_options(argc, argv, &opt)) {
        return 2;
    }
    if (opt.update) {
        return update_run();
    }
    update_cleanup();   /* (an update's leftovers) */
    if (opt.import != NULL) {   /* (hga --import <disc>: the library made, nothing played) */
        return library_import_from(opt.import, opt.hidden) ? 0 : 1;
    }
    if (!library_choose(opt.data, HG2_DEFAULT_DATA, opt.hidden)) {
        return 1;
    }
    {   /* (tests: only --mod's, or a folder named with --mods) */
        char folder[1100];

        if (opt.mods_folder != NULL) {
            snprintf(folder, sizeof(folder), "%s/", opt.mods_folder);
        }
        mods_find(opt.mods_folder != NULL ? folder : opt.test != NULL ? NULL : library_mods_dir(), opt.mods, opt.nmods);
    }
    if (!platform_open("OpenHuey", 1280, 720, opt.hidden, opt.gl33) || !render_init()) {
        return 1;
    }

    memset(e, 0, sizeof(*e));
    sprites_init();
    way_read();
    platform_size(&e->width, &e->height);   /* (frames ticked before the first draw - tests, --eval - see it) */
    e->room.id = -1;
    e->camera = (Camera){vec3(0, 0, 0), 0, 0, 1.0f, 5.0f, 20000.0f, 1.0f, 0.0f};
    load_world(&e->world);
    if (!sound_open()) {   /* (none: the game is silent) */
        fprintf(stderr, "openhuey: no sound (%s)\n", SDL_GetError());
    }
    {   /* the reverb's presets: libsd's, from the game's modules beside the data folder */
        size_t n = 0;
        uint8_t *libsd = files_read("../MODULES/LIBSD.IRX", &n);

        if (!snddrv_reverb_setup(libsd, n)) {
            fprintf(stderr, "openhuey: no MODULES/LIBSD.IRX on the disc: no reverb\n");
        }
        free(libsd);
    }
    e->testing = opt.test != NULL;
    movie_game_clock(opt.test != NULL || opt.frames > 0);   /* (headless runs: the same frames each run) */
    sFullTests = opt.full;
    start_scripts(e, (opt.hidden || opt.no_title) && !opt.title);
    for (i = 0; i < opt.nevals; i++) {
        forth_eval(e->forth, opt.evals[i], strlen(opt.evals[i]), "--eval");
    }
    if (opt.test != NULL) {   /* (its folder a root too: its USING:s, e.g. tester) */
        char root[1024], *slash;
        int failed;

        snprintf(root, sizeof(root), "%s", opt.test);
        slash = strrchr(root, '/');
        if (slash != NULL) {
            *slash = 0;
            forth_add_root(e->forth, root);
            slash = strrchr(root, '/');   /* and the folder above (tests/: shared helpers) */
            if (slash != NULL) {
                *slash = 0;
                forth_add_root(e->forth, root);
            }
        }
        if (!opt.full) {   /* (a quick run: to the file's full-suite) */
            static const char quick[] = "USING: tester ; -1 quick-tests !";
            forth_eval(e->forth, quick, strlen(quick), "--test");
        }
        failed = forth_include(e->forth, opt.test) != 0;
        return failed ? 1 : sTestStatus;
    }

    fprintf(stderr, "openhuey: %d pictures a second\n", sSmooth ? 60 : 30);
    if (sSmooth && opt.frames == 0) {
        /* the screen's own rhythm sets the pace: a swap returns as the screen takes the picture, a
         * little before or after the next one's time by our clock - which waited it out, then just
         * missed the screen's next turn, time and again. What it is early by is owed: lag goes below 0,
         * so the game's speed stays its own */
        early = 4000000;
        sHold = 1;
        SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    }
    last = SDL_GetTicksNS();
    while (!forth_bye(e->forth)) {
        Uint64 now = SDL_GetTicksNS();
        int ticks = 0;

        platform_poll(&e->input);
        if (e->input.quit) {
            break;
        }
        if (e->input.fullscreen_toggle) {
            gRender.fullscreen = !gRender.fullscreen;
        }
        if (!opt.hidden && gRender.fullscreen != fullscreen) {   /* (the setting: F11, the menu, the saved one) */
            fullscreen = gRender.fullscreen;
            platform_fullscreen(fullscreen);
        }
        if (e->input.pressed[SDL_SCANCODE_GRAVE]) {
            e->console.open = !e->console.open;
            e->input.pressed[SDL_SCANCODE_GRAVE] = false;   /* (taken here, once) */
        }
        if (e->console.open != typing) {   /* (opened or shut by ` or by a script: console!) */
            typing = e->console.open;
            platform_text_input(typing);
        }
        if (e->console.open) {
            console_update(&e->console, &e->input, e->forth);
            /* the game sees no keys while typing */
            e->input.keys = kNoKeys;
            memset(e->input.pressed, 0, sizeof(e->input.pressed));
            e->input.mouse_dx = e->input.mouse_dy = 0;
        }

        /* fixed ticks: as many as real time asks for - in --frames runs exactly one a frame, whatever
         * the time (else a faster or slower frame gave another count of ticks: not the same frames
         * each run) */
        lag += (Sint64)(now - last);
        last = now;
        if (opt.frames > 0) {
            lag = tick_ns;
        }
        while (lag >= tick_ns - early && ticks < 4 && !(whole && early > 0 && lag < tick_ns)) {
            scene_skip(e);
            engine_tick(e);
            memset(e->input.pressed, 0, sizeof(e->input.pressed));   /* presses count once */
            e->input.mouse_dx = e->input.mouse_dy = 0;
            lag -= tick_ns;
            ticks++;
        }
        if (ticks == 4) {
            lag = 0;   /* far behind (a stall): don't try to catch up */
        }
        if (bind_engine_reset_wanted()) {   /* (between frames: no handler running) */
            soft_reset(e, (opt.hidden || opt.no_title) && !opt.title);
            continue;
        }

        if (sSmooth) {
            if (ticks > 0) {
                keep_tick(e);
                draw_between(e);
                whole = 1;
                if (opt.frames == 0) {
                    continue;
                }
            }
            if (whole && (lag >= tick_ns / 2 - early || opt.frames > 0)) {
                whole = 0;
                draw(e);
                if (opt.frames > 0 && ++frame >= opt.frames) {
                    break;
                }
                continue;
            }
            {
                Sint64 wait = (whole ? tick_ns / 2 : tick_ns) - early - lag;

                SDL_DelayNS(wait > 2000000 ? (Uint64)wait - 1000000u : 0);
            }
            continue;
        }
        if (ticks == 0 && opt.frames == 0) {   /* (the picture changes only with a tick: 30 a second) */
            SDL_DelayNS(tick_ns - lag > 2000000 ? (Uint64)(tick_ns - lag) - 1000000u : 0);
            continue;
        }
        draw(e);
        if (opt.frames > 0 && ++frame >= opt.frames) {
            break;
        }
    }

    for (i = 0; i < MAX_ACTORS; i++) {
        if (e->actors[i].used) {
            actor_free(&e->actors[i]);
        }
    }
    room_free(&e->room);
    forth_free(e->forth);
    render_shutdown();
    platform_close();
    return 0;
}
