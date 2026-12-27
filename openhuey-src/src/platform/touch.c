#include "touch.h"
#include "touchicons.h"

#include "../render/render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define ICON_SIZE 256

/* where a button belongs */
enum { IN_PLAY, IN_MENU, IN_SCENE };
/* a button: its icon; its place in units of the window's height, from the right edge (x < 0) or
 * the left, and from the top; its key; the bits it is there for (of touch_can / touch_menu; 0: always) */
typedef struct TouchButton {
    int in, icon;
    float x, y, r;
    SDL_Scancode key;
    int needs;
} TouchButton;

static const TouchButton kButtons[] = {
    {IN_PLAY, ICON_HAND, -0.20f, 0.74f, 0.115f, SDL_SCANCODE_C, 0},            /* circle: the action */
    {IN_PLAY, ICON_RUN, -0.46f, 0.84f, 0.090f, SDL_SCANCODE_X, 0},             /* cross, held */
    {IN_PLAY, ICON_KICK, -0.43f, 0.61f, 0.080f, SDL_SCANCODE_Z, 0},            /* square */
    {IN_PLAY, ICON_THROW, -0.17f, 0.48f, 0.070f, SDL_SCANCODE_V, CAN_THROW},   /* triangle */
    {IN_PLAY, ICON_DROP, -0.17f, 0.48f, 0.070f, SDL_SCANCODE_V, CAN_SET_DOWN},
    {IN_PLAY, ICON_CROUCH, -0.66f, 0.70f, 0.070f, SDL_SCANCODE_Q, 0},          /* L1, held */
    {IN_PLAY, ICON_BACK, -0.69f, 0.89f, 0.070f, SDL_SCANCODE_E, 0},            /* R1 */
    {IN_PLAY, ICON_PAW, -0.44f, 0.36f, 0.075f, SDL_SCANCODE_F, CAN_COMMAND},   /* R3 and the right stick */
    {IN_PLAY, ICON_BAG, -0.13f, 0.12f, 0.070f, SDL_SCANCODE_TAB, 0},           /* select: the menu */
    {IN_PLAY, ICON_PAUSE, 0.13f, 0.12f, 0.065f, SDL_SCANCODE_RETURN, 0},       /* start */
    {IN_PLAY, ICON_VIEW, 0.30f, 0.12f, 0.065f, SDL_SCANCODE_F14, 0},           /* over her shoulder, or the game's shots */

    {IN_MENU, ICON_YES, -0.20f, 0.74f, 0.105f, SDL_SCANCODE_X, MENU_OK},
    {IN_MENU, ICON_YES, -0.20f, 0.74f, 0.105f, SDL_SCANCODE_C, MENU_ACT},
    {IN_MENU, ICON_SKIP, -0.20f, 0.74f, 0.105f, SDL_SCANCODE_V, MENU_SKIP},
    {IN_MENU, ICON_SKIP, -0.20f, 0.74f, 0.105f, SDL_SCANCODE_RETURN, MENU_START_SKIPS},
    {IN_MENU, ICON_NO, -0.45f, 0.84f, 0.085f, SDL_SCANCODE_V, MENU_BACK},
    {IN_MENU, ICON_SORT, -0.42f, 0.61f, 0.075f, SDL_SCANCODE_Z, MENU_SORT},
    {IN_MENU, ICON_RESET, -0.42f, 0.61f, 0.075f, SDL_SCANCODE_Z, MENU_RESET},
    {IN_MENU, ICON_GEAR, -0.17f, 0.49f, 0.070f, SDL_SCANCODE_C, MENU_SETTINGS},
    {IN_MENU, ICON_LEFT, 0.13f, 0.32f, 0.070f, SDL_SCANCODE_Q, MENU_PAGES},
    {IN_MENU, ICON_RIGHT, -0.13f, 0.32f, 0.070f, SDL_SCANCODE_E, MENU_PAGES},
    {IN_MENU, ICON_PLAY, 0.13f, 0.12f, 0.070f, SDL_SCANCODE_RETURN, MENU_RESUME},
    {IN_MENU, ICON_SKIP, 0.13f, 0.12f, 0.070f, SDL_SCANCODE_RETURN, MENU_DONE},
    {IN_MENU, ICON_LIST, -0.13f, 0.12f, 0.070f, SDL_SCANCODE_TAB, MENU_LIST},
    {IN_MENU, ICON_UP, 0.36f, 0.58f, 0.078f, SDL_SCANCODE_UP, MENU_ARROWS},
    {IN_MENU, ICON_DOWN, 0.36f, 0.86f, 0.078f, SDL_SCANCODE_DOWN, MENU_ARROWS},
    {IN_MENU, ICON_LEFT, 0.20f, 0.72f, 0.078f, SDL_SCANCODE_LEFT, MENU_ARROWS},
    {IN_MENU, ICON_RIGHT, 0.52f, 0.72f, 0.078f, SDL_SCANCODE_RIGHT, MENU_ARROWS},

    /* (a scene on, whatever the scripts say of it: paused, or skipped at one tap - pause.fs, main.c scene_skip) */
    {IN_SCENE, ICON_PAUSE, 0.13f, 0.12f, 0.065f, SDL_SCANCODE_RETURN, 0},
    {IN_SCENE, ICON_SKIP, -0.13f, 0.12f, 0.080f, SDL_SCANCODE_F13, 0},
};
#define NBUTTONS (int)(sizeof(kButtons) / sizeof(kButtons[0]))

/* pushed from the paw: up, down, right, left - what each tells Hewie (the right stick's gestures) */
static const struct { int icon; float x, y; SDL_Scancode key; } kCommands[4] = {
    {ICON_GO, 0.0f, -1.0f, SDL_SCANCODE_I},
    {ICON_COME, 0.0f, 1.0f, SDL_SCANCODE_K},
    {ICON_HEART, 1.0f, 0.0f, SDL_SCANCODE_L},
    {ICON_SCOLD, -1.0f, 0.0f, SDL_SCANCODE_J},
};

/* what was told last, and for how many ticks yet it counts */
#define TOLD 4
typedef struct Told { int what, left; } Told;
static Told sMenu, sNear, sCan;
static int sScene;

static void tell(Told *t, int what) {
    t->what = what;
    t->left = TOLD;
}
void touch_menu(int bits) { tell(&sMenu, bits); }
void touch_near(int what) { tell(&sNear, what); }
void touch_can(int bits) { tell(&sCan, bits); }
void touch_scene(int scene) { sScene = scene; }

/* the game held for this many ticks with no screen saying what it reads: some menu is up, and a
 * list's buttons (the arrows, yes, back) are what it can need - hers do nothing there */
#define HELD 5
static int sHeld;
static int untold(void) { return sHeld >= HELD && sMenu.left <= 0; }
static int menu_bits(void) { return untold() ? MENU_OK | MENU_BACK | MENU_ARROWS : sMenu.what; }

static void forget(Told *t) { t->left -= t->left > 0; }
void touch_ticked(int paused) {
    forget(&sMenu);
    forget(&sNear);
    forget(&sCan);
    sHeld = paused && sMenu.left <= 0 ? sHeld + (sHeld < HELD) : 0;
}

static int where(void) { return sMenu.left > 0 || untold() ? IN_MENU : sScene != SCENE_NONE ? IN_SCENE : IN_PLAY; }

static bool there(const TouchButton *b) {
    const int in = where();

    if (b->in != in) {
        return false;
    }
    if (in == IN_PLAY && sCan.left <= 0) {
        return b->needs != CAN_SET_DOWN;   /* (not told: all, the triangle once) */
    }
    return b->needs == 0 || (b->needs & (in == IN_MENU ? menu_bits() : sCan.what)) != 0;
}

bool touch_shows(SDL_Scancode key) {
    int i;

    for (i = 0; i < NBUTTONS; i++) {
        if (kButtons[i].key == key && there(&kButtons[i])) {
            return true;
        }
    }
    return false;
}

void touch_forget(void) { sHeld = sMenu.left = sNear.left = sCan.left = 0; }

static int icon_of(const TouchButton *b) {
    static const int kNear[] = {ICON_HAND, ICON_HAND, ICON_LOOK, ICON_HIDE, ICON_DOOR, ICON_LADDER};

    return b->icon == ICON_HAND && sNear.left > 0 && sNear.what > 0 && sNear.what <= NEAR_LADDER ? kNear[sNear.what] : b->icon;
}

#define STICK_RADIUS 0.16f   /* (a finger this far from where it landed: the stick right over) */
#define STICK_DEAD 0.2f
#define STICK_KEY 0.5f
#define SWIPE 0.09f          /* (this far: pushed that way) */
#define STILL 0.025f         /* (no further: a tap, where a push turns the view) */
#define FAN 0.19f            /* (Hewie's commands: this far from the paw) */
#define TAP_NS 300000000ull
#define STAY_NS 500000000ull   /* (the paw held still this long: stay, not come) */

enum { FREE, STICK, BUTTON, COMMAND, LOOSE };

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
static float sLook[2];

void touch_look(float *dx, float *dy) {
    *dx = sLook[0];
    *dy = sLook[1];
    sLook[0] = sLook[1] = 0.0f;
}

void touch_open(void) {
    memset(sFinger, 0, sizeof(sFinger));
#ifdef __ANDROID__
    sSeen = 1;   /* (a phone: shown from the start) */
#else
    sSeen = SDL_getenv("OPENHUEY_TOUCH") != NULL;   /* (to look at them without one) */
#endif
}

static float button_x(const TouchButton *b) { return b->x < 0.0f ? sAspect + b->x : b->x; }

static int button_at(float x, float y) {
    int i;

    for (i = 0; i < NBUTTONS; i++) {
        float dx = x - button_x(&kButtons[i]), dy = y - kButtons[i].y, r = kButtons[i].r * 1.15f;

        if (there(&kButtons[i]) && dx * dx + dy * dy < r * r) {
            return i;
        }
    }
    return -1;
}

/* the way a finger is pushed from where it landed: 0 up, 1 down, 2 right, 3 left; -1 not far enough */
static int way_of(const Finger *f) {
    float dx = f->x - f->x0, dy = f->y - f->y0;

    if (dx * dx + dy * dy < SWIPE * SWIPE) {
        return -1;
    }
    return fabsf(dx) > fabsf(dy) ? (dx > 0.0f ? 2 : 3) : (dy > 0.0f ? 1 : 0);
}

/* what a finger on the paw tells Hewie, let go now: a gesture by its push; else to come, or held to stay */
static bool staying(const Finger *f) { return way_of(f) < 0 && SDL_GetTicksNS() - f->at >= STAY_NS; }
static SDL_Scancode told_hewie(const Finger *f) {
    const int way = way_of(f);

    return way >= 0 ? kCommands[way].key : staying(f) ? SDL_SCANCODE_F : SDL_SCANCODE_K;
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
        if (f->button >= 0 && kButtons[f->button].icon == ICON_PAW) {
            f->kind = COMMAND;   /* (told as it is let go) */
        } else if (f->button >= 0) {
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
    if ((f->kind == LOOSE || f->kind == BUTTON) && where() == IN_PLAY) {
        sLook[0] += x - f->x;
        sLook[1] += y - f->y;
    }
    f->x = x;
    f->y = y;
    if (e->type == SDL_EVENT_FINGER_UP) {
        SDL_Scancode k = SDL_SCANCODE_UNKNOWN;

        if (f->kind == COMMAND) {
            k = told_hewie(f);
        } else if (f->kind == LOOSE && where() == IN_PLAY && SDL_GetTicksNS() - f->at < TAP_NS &&
                   hypotf(x - f->x0, y - f->y0) < (gRender.third_person ? STILL : SWIPE)) {
            k = SDL_SCANCODE_C;
        }
        if (k != SDL_SCANCODE_UNKNOWN) {
            in->pressed[k] = true;
            sTapped[k] = true;
        }
    }
    if (e->type != SDL_EVENT_FINGER_MOTION) {
        f->kind = FREE;
    }
}

void touch_poll(Input *in, bool *held) {
    static const SDL_Scancode kKeys[4] = {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S};
    static const SDL_Scancode kArrows[4] = {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN};
    const bool menu = where() == IN_MENU;   /* (some of the menus read the arrows alone) */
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
        } else if (f->kind == LOOSE && menu && way_of(f) >= 0) {
            held[kCommands[way_of(f)].key] = true;   /* (the galleries: the right stick held over) */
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
            if (menu) {
                held[kArrows[i]] = true;
                in->pressed[kArrows[i]] = in->pressed[kArrows[i]] || !sWas[i];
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

/* a button: pressed, lit (it would do something here), its colours so many times fainter */
static void button(int which, float x, float y, float r, int down, int lit, uint32_t faint) {
#define FAINT(c) (((c) & 0xFFFFFF00u) | (((c) & 0xFFu) / faint))
    put(ICON_DISC, x, y, r, FAINT(down ? 0xB8925AB0u : lit ? 0x5A421CB0u : 0x14101080u));
    put(ICON_RING, x, y, r, FAINT(down || lit ? 0xFFE9C0E0u : 0xC8AA78A0u));
    put(which, x, y, r * 0.74f, FAINT(down || lit ? 0xFFFFFFFFu : 0xF0E6D4C8u));
#undef FAINT
}


void touch_draw(int w, int h) {
    const float u = (float)h, scale = u >= 900.0f ? 3.0f : 2.0f;
    const Finger *commanding = NULL;
    uint32_t faint;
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
    for (k = 0; k < 10; k++) {
        commanding = sFinger[k].kind == COMMAND ? &sFinger[k] : commanding;
    }
    faint = commanding != NULL || (where() == IN_PLAY && sScene == SCENE_ON) ? 3 : 1;
    for (i = 0; i < NBUTTONS; i++) {
        const TouchButton *b = &kButtons[i];
        float x = button_x(b) * u, y = b->y * u, r = b->r * u;
        int which = icon_of(b), down = 0;

        if (!there(b)) {
            continue;
        }
        for (k = 0; k < 10; k++) {
            down |= (sFinger[k].kind == BUTTON || sFinger[k].kind == COMMAND) && sFinger[k].button == i;
        }
        if (b->icon == ICON_PAW && commanding != NULL && staying(commanding)) {
            which = ICON_SIT;
        }
        button(which, x, y, r, down, (b->icon == ICON_HAND && sNear.left > 0 && sNear.what != NEAR_NOTHING) || (b->icon == ICON_VIEW && gRender.third_person), down ? 1 : faint);
    }
    if (commanding != NULL) {   /* Hewie's commands round the paw, the one pushed at lit */
        const TouchButton *b = &kButtons[commanding->button];
        const int way = way_of(commanding);

        for (i = 0; i < 4; i++) {
            button(kCommands[i].icon, (button_x(b) + kCommands[i].x * FAN) * u, (b->y + kCommands[i].y * FAN) * u,
                   0.075f * u, i == way, 0, 1);
        }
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
