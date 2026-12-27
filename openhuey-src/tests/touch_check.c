/* The paw button (src/platform/touch.c): what a tap, a hold and a push from it tell Hewie. No window, no disc:
 * the file itself with what it draws with stubbed. */
#include "../src/platform/touch.c"

RenderSettings gRender;
void platform_size(int *w, int *h) { *w = 1600; *h = 900; }

static int finger(Uint32 type, float x, float y, Input *in) {
    SDL_Event e;

    memset(&e, 0, sizeof(e));
    e.type = type;
    e.tfinger.fingerID = 7;
    e.tfinger.x = x;
    e.tfinger.y = y;
    touch_event(&e, in);
    return 0;
}

/* down on the paw, held `ms`, let go (dx, dy) heights away: the one key told, 0 none or several */
static int told(float dx, float dy, int ms) {
    static Input in;
    int i, k = 0, n = 0;
    float x = 0, y = 0;

    for (i = 0; i < NBUTTONS; i++) {
        if (kButtons[i].icon == ICON_PAW) {
            x = 1600.0f / 900.0f + kButtons[i].x;
            y = kButtons[i].y;
        }
    }
    memset(&in, 0, sizeof(in));
    finger(SDL_EVENT_FINGER_DOWN, x / (1600.0f / 900.0f), y, &in);
    finger(SDL_EVENT_FINGER_MOTION, (x + dx) / (1600.0f / 900.0f), y + dy, &in);
    SDL_Delay((Uint32)ms);
    finger(SDL_EVENT_FINGER_UP, (x + dx) / (1600.0f / 900.0f), y + dy, &in);
    for (i = 0; i < SDL_SCANCODE_COUNT; i++) {
        if (in.pressed[i]) {
            k = i;
            n++;
        }
    }
    return n == 1 ? k : 0;
}

static int sBad;
static void want(const char *what, int got, int key) {
    if (got != key) {
        printf("FAIL %s: key %d, not %d\n", what, got, key);
        sBad++;
    }
}

int main(void) {
    want("a tap: come", told(0, 0, 10), SDL_SCANCODE_K);
    want("held still: stay", told(0.01f, 0, 560), SDL_SCANCODE_F);
    want("pushed up: go", told(0, -0.2f, 10), SDL_SCANCODE_I);
    want("pushed down: come", told(0, 0.2f, 10), SDL_SCANCODE_K);
    want("pushed right: praise", told(0.2f, 0, 10), SDL_SCANCODE_L);
    want("pushed left, slowly: scold", told(-0.2f, 0, 560), SDL_SCANCODE_J);
    printf("touch_check: %d failed\n", sBad);
    return sBad != 0;
}
