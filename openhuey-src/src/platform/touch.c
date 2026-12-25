#include "touch.h"

#include "../render/render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* places in units of the window's height, from the right edge (x < 0) or the left, and from the top */
typedef struct TouchButton {
    const char *label;
    float x, y, r;
    SDL_Scancode key;
} TouchButton;

static const TouchButton kButtons[] = {
    {"O", -0.14f, 0.66f, 0.085f, SDL_SCANCODE_C},   /* circle */
    {"X", -0.32f, 0.84f, 0.085f, SDL_SCANCODE_X},   /* cross: run */
    {"SQ", -0.50f, 0.66f, 0.085f, SDL_SCANCODE_Z},  /* square */
    {"TR", -0.32f, 0.48f, 0.085f, SDL_SCANCODE_V},  /* triangle */
    {"L1", 0.14f, 0.09f, 0.065f, SDL_SCANCODE_Q},
    {"R1", -0.14f, 0.09f, 0.065f, SDL_SCANCODE_E},
    {"R3", -0.34f, 0.09f, 0.065f, SDL_SCANCODE_F},
    {"MENU", 0.36f, 0.09f, 0.065f, SDL_SCANCODE_TAB},
    {"START", 0.58f, 0.09f, 0.065f, SDL_SCANCODE_RETURN},
};
#define NBUTTONS (int)(sizeof(kButtons) / sizeof(kButtons[0]))

#define STICK_RADIUS 0.16f   /* (a finger this far from where it landed: the stick right over) */
#define STICK_DEAD 0.2f
#define STICK_KEY 0.5f
#define SWIPE 0.12f          /* (this far: a gesture) */
#define TAP_NS 300000000ull

enum { FREE, STICK, BUTTON, LOOSE, SPENT };

typedef struct Finger {
    int kind, button;
    SDL_FingerID id;
    float x0, y0, x, y;      /* in heights */
    Uint64 at;
} Finger;

static Finger sFinger[10];
static int sSeen;
static float sAspect = 16.0f / 9.0f;
static bool sTapped[SDL_SCANCODE_COUNT];   /* (a tap's key held one frame, for the scripts that ask what is held) */
static bool sWas[4];

void touch_open(void) {
    memset(sFinger, 0, sizeof(sFinger));
#ifdef __ANDROID__
    sSeen = 1;   /* (a phone: shown from the start) */
#endif
}

static float button_x(const TouchButton *b) {
    return b->x < 0.0f ? sAspect + b->x : b->x;
}

static int button_at(float x, float y) {
    int i;

    for (i = 0; i < NBUTTONS; i++) {
        float dx = x - button_x(&kButtons[i]), dy = y - kButtons[i].y, r = kButtons[i].r * 1.15f;

        if (dx * dx + dy * dy < r * r) {
            return i;
        }
    }
    return -1;
}

static Finger *finger_of(SDL_FingerID id) {
    int i;

    for (i = 0; i < 10; i++) {
        if (sFinger[i].kind != FREE && sFinger[i].id == id) {
            return &sFinger[i];
        }
    }
    return NULL;
}

void touch_event(const SDL_Event *e, Input *in) {
    float x, y;
    int w = 0, h = 0, i;
    Finger *f;

    platform_size(&w, &h);
    if (h > 0) {
        sAspect = (float)w / (float)h;
    }
    x = e->tfinger.x * sAspect;
    y = e->tfinger.y;
    f = finger_of(e->tfinger.fingerID);
    if (e->type == SDL_EVENT_FINGER_DOWN) {
        int stick = 0;

        sSeen = 1;
        for (i = 0; i < 10; i++) {
            stick |= sFinger[i].kind == STICK;
        }
        for (i = 0; f == NULL && i < 10; i++) {
            f = sFinger[i].kind == FREE ? &sFinger[i] : NULL;
        }
        if (f == NULL) {
            return;
        }
        f->id = e->tfinger.fingerID;
        f->x0 = f->x = x;
        f->y0 = f->y = y;
        f->at = SDL_GetTicksNS();
        f->button = button_at(x, y);
        if (f->button >= 0) {
            f->kind = BUTTON;
            in->pressed[kButtons[f->button].key] = true;
            sTapped[kButtons[f->button].key] = true;
        } else {
            f->kind = x < sAspect * 0.45f && !stick ? STICK : LOOSE;
        }
        return;
    }
    if (f == NULL) {
        return;
    }
    f->x = x;
    f->y = y;
    if (f->kind == LOOSE) {
        float dx = f->x - f->x0, dy = f->y - f->y0;

        if (dx * dx + dy * dy > SWIPE * SWIPE) {   /* up I, down K, right L, left J (platform.c pad_gestures) */
            SDL_Scancode k = fabsf(dx) > fabsf(dy) ? (dx > 0.0f ? SDL_SCANCODE_L : SDL_SCANCODE_J)
                                                   : (dy > 0.0f ? SDL_SCANCODE_K : SDL_SCANCODE_I);

            in->pressed[k] = true;
            f->kind = SPENT;
        } else if (e->type == SDL_EVENT_FINGER_UP && SDL_GetTicksNS() - f->at < TAP_NS) {
            in->pressed[SDL_SCANCODE_C] = true;
            sTapped[SDL_SCANCODE_C] = true;
        }
    }
    if (e->type != SDL_EVENT_FINGER_MOTION) {
        f->kind = FREE;
    }
}

void touch_poll(Input *in, bool *held) {
    static const SDL_Scancode kKeys[4] = {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S};
    float sx = 0.0f, sy = 0.0f;
    bool now[4];
    int i;

    if (!sSeen) {
        return;
    }
    for (i = 0; i < SDL_SCANCODE_COUNT; i++) {
        held[i] = held[i] || sTapped[i];
        sTapped[i] = false;
    }
    for (i = 0; i < 10; i++) {
        const Finger *f = &sFinger[i];

        if (f->kind == BUTTON) {
            held[kButtons[f->button].key] = true;
        } else if (f->kind == STICK) {
            float len;

            sx = (f->x - f->x0) / STICK_RADIUS;
            sy = (f->y - f->y0) / STICK_RADIUS;
            len = sqrtf(sx * sx + sy * sy);
            if (len < STICK_DEAD) {
                sx = sy = 0.0f;
            } else if (len > 1.0f) {
                sx /= len;
                sy /= len;
            }
        }
    }
    if (sx != 0.0f || sy != 0.0f) {
        in->stick_x = sx;
        in->stick_y = sy;
    }
    now[0] = sx < -STICK_KEY;
    now[1] = sx > STICK_KEY;
    now[2] = sy < -STICK_KEY;
    now[3] = sy > STICK_KEY;
    for (i = 0; i < 4; i++) {
        if (now[i]) {
            held[kKeys[i]] = true;
            if (!sWas[i]) {
                in->pressed[kKeys[i]] = true;
            }
        }
        sWas[i] = now[i];
    }
}

/* OPENHUEY_FPS set (the Android app does): the pictures drawn in the last second and the longest
 * wait between two, at the top; every tenth second to the log too */
static void draw_rate(int w, float scale) {
    static int sOn = -1, sFrames, sLines;
    static Uint64 sFrom, sLast, sWorst;
    static char sLine[64];
    Uint64 now = SDL_GetTicksNS();
    int n;

    if (sOn < 0) {
        sOn = SDL_getenv("OPENHUEY_FPS") != NULL;
        sFrom = sLast = now;
    }
    if (!sOn) {
        return;
    }
    sFrames++;
    if (now - sLast > sWorst) {
        sWorst = now - sLast;
    }
    sLast = now;
    if (now - sFrom >= SDL_NS_PER_SECOND) {
        SDL_snprintf(sLine, sizeof(sLine), "%.0f fps, %d ms", (double)sFrames * 1e9 / (double)(now - sFrom),
                     (int)(sWorst / SDL_NS_PER_MS));
        if (sLines++ % 10 == 0) {
            fprintf(stderr, "rate: %s\n", sLine);
        }
        sFrames = 0;
        sWorst = 0;
        sFrom = now;
    }
    n = (int)strlen(sLine);
    render_text(((float)w - render_text_width(scale, n)) / 2.0f, render_line_height(scale) * 3.0f, scale, 0xFFFFFFB0, sLine, n);
}

void touch_draw(int w, int h) {
    float u = (float)h, scale = (float)h / 360.0f;
    int i, k;

    draw_rate(w, scale);
    if (!sSeen || h <= 0) {
        return;
    }
    sAspect = (float)w / (float)h;
    for (i = 0; i < NBUTTONS; i++) {
        const TouchButton *b = &kButtons[i];
        float x = button_x(b) * u, y = b->y * u, r = b->r * u * 0.8f;
        int n = (int)strlen(b->label), down = 0;

        for (k = 0; k < 10; k++) {
            down |= sFinger[k].kind == BUTTON && sFinger[k].button == i;
        }
        render_rect(x - r, y - r, r * 2.0f, r * 2.0f, down ? 0xFFFFFF60 : 0xFFFFFF1C);
        render_text(x - render_text_width(scale, n) / 2.0f, y - render_line_height(scale) / 2.0f, scale, 0xFFFFFF90,
                    b->label, n);
    }
    for (k = 0; k < 10; k++) {
        const Finger *f = &sFinger[k];

        if (f->kind == STICK) {
            float r = STICK_RADIUS * u, d = r * 0.3f;

            render_rect(f->x0 * u - r, f->y0 * u - r, r * 2.0f, r * 2.0f, 0xFFFFFF14);
            render_rect(f->x * u - d, f->y * u - d, d * 2.0f, d * 2.0f, 0xFFFFFF50);
        }
    }
    render_end();
}
