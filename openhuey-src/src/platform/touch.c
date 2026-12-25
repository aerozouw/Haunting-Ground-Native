#include "touch.h"
#include "touchicons.h"

#include "../render/render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* a button's icon in each mode (NONE: not there), its place in units of the window's height, from
 * the right edge (x < 0) or the left, and from the top */
#define NONE (-1)
#define ICON_SIZE 256
typedef struct TouchButton {
    int icon[4];
    float x, y, r;
    SDL_Scancode key;
    float menu_x, menu_y;   /* its place in a menu (0: the same) */
} TouchButton;

static const TouchButton kButtons[] = {
    {{ICON_HAND, NONE, NONE, NONE}, -0.20f, 0.74f, 0.105f, SDL_SCANCODE_C},            /* circle: the action */
    {{ICON_RUN, ICON_YES, NONE, NONE}, -0.45f, 0.84f, 0.090f, SDL_SCANCODE_X},         /* cross */
    {{ICON_KICK, ICON_SORT, NONE, NONE}, -0.41f, 0.60f, 0.080f, SDL_SCANCODE_Z},       /* square */
    {{ICON_DROP, ICON_NO, NONE, ICON_SKIP}, -0.18f, 0.49f, 0.070f, SDL_SCANCODE_V},    /* triangle */
    {{ICON_CROUCH, ICON_LEFT, NONE, NONE}, -0.66f, 0.70f, 0.070f, SDL_SCANCODE_Q, -0.86f, 0.86f},     /* L1 */
    {{ICON_BACK, ICON_RIGHT, NONE, NONE}, -0.68f, 0.89f, 0.070f, SDL_SCANCODE_E, -0.67f, 0.86f},      /* R1 */
    {{ICON_PAW, NONE, NONE, NONE}, -0.37f, 0.39f, 0.070f, SDL_SCANCODE_F},             /* R3: to Hewie */
    {{ICON_BAG, NONE, NONE, NONE}, -0.13f, 0.12f, 0.070f, SDL_SCANCODE_TAB},           /* select: the menu */
    {{ICON_PAUSE, NONE, ICON_PAUSE, ICON_PLAY}, 0.13f, 0.12f, 0.065f, SDL_SCANCODE_RETURN},   /* start */
};
#define NBUTTONS (int)(sizeof(kButtons) / sizeof(kButtons[0]))

static int sMode;

void touch_mode(int mode) { sMode = mode; }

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
    float x = sMode == TOUCH_MENU && b->menu_x != 0.0f ? b->menu_x : b->x;

    return x < 0.0f ? sAspect + x : x;
}

static float button_y(const TouchButton *b) {
    return sMode == TOUCH_MENU && b->menu_y != 0.0f ? b->menu_y : b->y;
}

static int button_at(float x, float y) {
    int i;

    for (i = 0; i < NBUTTONS; i++) {
        float dx = x - button_x(&kButtons[i]), dy = y - button_y(&kButtons[i]), r = kButtons[i].r * 1.15f;

        if (kButtons[i].icon[sMode] != NONE && dx * dx + dy * dy < r * r) {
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
        } else if (sMode != TOUCH_MENU && e->type == SDL_EVENT_FINGER_UP && SDL_GetTicksNS() - f->at < TAP_NS) {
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

/* OPENHUEY_FPS set (the Android app does): the pictures shown in the last second and the longest
 * wait between two (at 60 a second 16.7 ms at best), at the top; every tenth second to the log too */
static char sRate[64];

void touch_shown(void) {
    static int sOn = -1, sFrames, sLines;
    static Uint64 sFrom, sLast, sWorst;
    Uint64 now = SDL_GetTicksNS();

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
        SDL_snprintf(sRate, sizeof(sRate), "%.0f fps  %.0f ms", (double)sFrames * 1e9 / (double)(now - sFrom),
                     (double)sWorst / SDL_NS_PER_MS);
        if (sLines++ % 10 == 0) {
            fprintf(stderr, "rate: %s\n", sRate);
        }
        sFrames = 0;
        sWorst = 0;
        sFrom = now;
    }
}

static GpuTexture icon(int which) {
    static GpuTexture sIcons[ICON_COUNT];

    if (sIcons[which] == 0) {
        static uint8_t px[ICON_SIZE * ICON_SIZE * 4];

        touchicon_draw(which, px, ICON_SIZE);
        sIcons[which] = render_texture(px, ICON_SIZE, ICON_SIZE);
    }
    return sIcons[which];
}

static void put(int which, float x, float y, float r, uint32_t rgba) {
    render_image(icon(which), x - r, y - r, r * 2.0f, r * 2.0f, rgba);
}

void touch_draw(int w, int h) {
    const float u = (float)h, scale = u >= 900.0f ? 3.0f : 2.0f;
    int i, k;

    if (sRate[0] != 0) {
        const float small = scale - 1.0f;
        const int n = (int)strlen(sRate);

        render_text(((float)w - render_text_width(small, n)) / 2.0f, render_line_height(small), small, 0xFFFFFF90, sRate, n);
    }
    if (!sSeen || h <= 0) {
        return;
    }
    render_blend_2d(0, 0);
    sAspect = (float)w / (float)h;
    for (i = 0; i < NBUTTONS; i++) {
        const TouchButton *b = &kButtons[i];
        float x = button_x(b) * u, y = button_y(b) * u, r = b->r * u;
        int down = 0;

        if (b->icon[sMode] == NONE) {
            continue;
        }
        for (k = 0; k < 10; k++) {
            down |= sFinger[k].kind == BUTTON && sFinger[k].button == i;
        }
        put(ICON_DISC, x, y, r, down ? 0xB8925AB0 : 0x14101080);
        put(ICON_RING, x, y, r, down ? 0xFFE9C0E0 : 0xC8AA78A0);
        put(b->icon[sMode], x, y, r * 0.74f, down ? 0xFFFFFFFF : 0xF0E6D4C8);
    }
    for (k = 0; k < 10; k++) {
        const Finger *f = &sFinger[k];

        if (f->kind == STICK) {
            float r = STICK_RADIUS * u, dx = (f->x - f->x0) * u, dy = (f->y - f->y0) * u, far = hypotf(dx, dy);

            if (far > r) {
                dx *= r / far;
                dy *= r / far;
            }
            put(ICON_DISC, f->x0 * u, f->y0 * u, r, 0x14101060);
            put(ICON_RING, f->x0 * u, f->y0 * u, r, 0xC8AA7880);
            put(ICON_DISC, f->x0 * u + dx, f->y0 * u + dy, r * 0.42f, 0xF0E6D490);
        }
    }
    render_end();
}
