/* The touch buttons' pictures (touchicons.h): each a few simple shapes, given by their distance and
 * so smooth at any size; drawn here, none of the game's. Places in -1..1, y down. */
#include "touchicons.h"

#include <math.h>
#include <stddef.h>

enum { END, LINE, ARC, BOX, OVAL, TRI, CUT = 16 };   /* (CUT +: taken out of what is there) */

typedef struct Shape {
    int kind;
    float a[7];
} Shape;

/* LINE x0 y0 x1 y1 r0 r1      a limb: round ends, as thick (half) as r0 and r1
 * ARC  x y radius half from to   a ring's part (degrees, clockwise from the right; 0 360 all of it)
 * BOX  x y half-w half-h corner turn(degrees)
 * OVAL x y half-w half-h turn
 * TRI  x0 y0 x1 y1 x2 y2 round */
#define MOST 20
static const Shape kIcons[ICON_COUNT][MOST] = {
    [ICON_HAND] = {   /* the action: a hand held out */
        {LINE, {-0.27f, 0.00f, -0.31f, -0.42f, 0.095f, 0.085f}},
        {LINE, {-0.07f, -0.05f, -0.08f, -0.60f, 0.100f, 0.090f}},
        {LINE, {0.13f, -0.04f, 0.15f, -0.54f, 0.100f, 0.088f}},
        {LINE, {0.32f, 0.04f, 0.37f, -0.34f, 0.090f, 0.076f}},
        {LINE, {-0.20f, 0.36f, -0.58f, 0.02f, 0.130f, 0.090f}},
        {BOX, {0.03f, 0.24f, 0.37f, 0.33f, 0.20f, 0.0f}},
        {LINE, {-0.04f, 0.45f, 0.12f, 0.45f, 0.200f, 0.200f}},
    },
    [ICON_RUN] = {
        {OVAL, {0.24f, -0.58f, 0.155f, 0.155f, 0.0f}},
        {LINE, {0.12f, -0.30f, -0.06f, 0.10f, 0.135f, 0.115f}},
        {LINE, {0.12f, -0.30f, 0.36f, -0.06f, 0.075f, 0.065f}},
        {LINE, {0.36f, -0.06f, 0.58f, -0.20f, 0.065f, 0.055f}},
        {LINE, {0.08f, -0.32f, -0.24f, -0.30f, 0.075f, 0.065f}},
        {LINE, {-0.24f, -0.30f, -0.38f, -0.04f, 0.065f, 0.055f}},
        {LINE, {-0.04f, 0.10f, 0.28f, 0.24f, 0.105f, 0.085f}},
        {LINE, {0.28f, 0.24f, 0.18f, 0.60f, 0.085f, 0.065f}},
        {LINE, {-0.08f, 0.10f, -0.20f, 0.42f, 0.105f, 0.085f}},
        {LINE, {-0.20f, 0.42f, -0.58f, 0.50f, 0.085f, 0.065f}},
        {LINE, {-0.72f, -0.20f, -0.52f, -0.20f, 0.030f, 0.030f}},
        {LINE, {-0.78f, 0.06f, -0.50f, 0.06f, 0.030f, 0.030f}},
    },
    [ICON_KICK] = {
        {OVAL, {-0.42f, -0.52f, 0.150f, 0.150f, 0.0f}},
        {LINE, {-0.34f, -0.24f, -0.18f, 0.14f, 0.130f, 0.115f}},
        {LINE, {-0.32f, -0.24f, -0.60f, -0.02f, 0.072f, 0.055f}},
        {LINE, {-0.30f, -0.22f, -0.02f, -0.24f, 0.072f, 0.055f}},
        {LINE, {-0.18f, 0.16f, -0.26f, 0.44f, 0.105f, 0.085f}},
        {LINE, {-0.26f, 0.44f, -0.20f, 0.72f, 0.085f, 0.065f}},
        {LINE, {-0.14f, 0.12f, 0.16f, 0.02f, 0.105f, 0.090f}},
        {LINE, {0.16f, 0.02f, 0.44f, -0.12f, 0.090f, 0.070f}},
        {LINE, {0.44f, -0.12f, 0.40f, -0.28f, 0.070f, 0.050f}},
        {LINE, {0.60f, -0.20f, 0.80f, -0.28f, 0.032f, 0.032f}},
        {LINE, {0.56f, -0.38f, 0.68f, -0.54f, 0.032f, 0.032f}},
        {LINE, {0.60f, -0.02f, 0.78f, 0.06f, 0.032f, 0.032f}},
    },
    [ICON_CROUCH] = {
        {OVAL, {0.30f, -0.22f, 0.150f, 0.150f, 0.0f}},
        {LINE, {0.12f, 0.00f, -0.28f, 0.24f, 0.130f, 0.125f}},
        {LINE, {-0.28f, 0.26f, 0.08f, 0.32f, 0.105f, 0.088f}},
        {LINE, {0.08f, 0.32f, -0.08f, 0.64f, 0.088f, 0.065f}},
        {LINE, {-0.08f, 0.64f, 0.08f, 0.66f, 0.060f, 0.050f}},
        {LINE, {0.14f, 0.02f, 0.34f, 0.26f, 0.070f, 0.058f}},
        {LINE, {0.34f, 0.26f, 0.46f, 0.52f, 0.058f, 0.050f}},
        {LINE, {-0.02f, -0.72f, -0.02f, -0.42f, 0.040f, 0.040f}},
        {TRI, {-0.18f, -0.42f, 0.14f, -0.42f, -0.02f, -0.24f, 0.030f}},
    },
    [ICON_BACK] = {   /* a step back */
        {OVAL, {0.30f, -0.56f, 0.150f, 0.150f, 0.0f}},
        {LINE, {0.24f, -0.28f, 0.28f, 0.12f, 0.130f, 0.115f}},
        {LINE, {0.26f, -0.28f, 0.52f, -0.08f, 0.072f, 0.058f}},
        {LINE, {0.22f, -0.28f, 0.06f, -0.02f, 0.072f, 0.058f}},
        {LINE, {0.30f, 0.12f, 0.46f, 0.38f, 0.105f, 0.085f}},
        {LINE, {0.46f, 0.38f, 0.50f, 0.70f, 0.085f, 0.065f}},
        {LINE, {0.26f, 0.12f, 0.10f, 0.40f, 0.105f, 0.085f}},
        {LINE, {0.10f, 0.40f, -0.08f, 0.68f, 0.085f, 0.065f}},
        {LINE, {-0.30f, 0.10f, -0.62f, 0.10f, 0.055f, 0.055f}},
        {TRI, {-0.52f, -0.10f, -0.52f, 0.30f, -0.76f, 0.10f, 0.035f}},
    },
    [ICON_DROP] = {   /* put down what is held */
        {LINE, {0.00f, -0.62f, 0.00f, 0.00f, 0.090f, 0.090f}},
        {TRI, {-0.30f, -0.08f, 0.30f, -0.08f, 0.00f, 0.26f, 0.050f}},
        {LINE, {-0.52f, 0.22f, -0.52f, 0.54f, 0.070f, 0.070f}},
        {LINE, {-0.52f, 0.54f, 0.52f, 0.54f, 0.070f, 0.070f}},
        {LINE, {0.52f, 0.54f, 0.52f, 0.22f, 0.070f, 0.070f}},
    },
    [ICON_PAW] = {   /* Hewie */
        {OVAL, {0.00f, 0.26f, 0.34f, 0.27f, 0.0f}},
        {OVAL, {-0.20f, 0.40f, 0.20f, 0.17f, -20.0f}},
        {OVAL, {0.20f, 0.40f, 0.20f, 0.17f, 20.0f}},
        {OVAL, {-0.52f, -0.04f, 0.125f, 0.185f, -24.0f}},
        {OVAL, {-0.20f, -0.38f, 0.135f, 0.205f, -8.0f}},
        {OVAL, {0.20f, -0.38f, 0.135f, 0.205f, 8.0f}},
        {OVAL, {0.52f, -0.04f, 0.125f, 0.185f, 24.0f}},
    },
    [ICON_BAG] = {
        {ARC, {0.00f, -0.42f, 0.18f, 0.055f, 180.0f, 360.0f}},
        {BOX, {0.00f, 0.14f, 0.44f, 0.52f, 0.20f, 0.0f}},
        {BOX, {-0.52f, 0.28f, 0.07f, 0.24f, 0.06f, 0.0f}},
        {BOX, {0.52f, 0.28f, 0.07f, 0.24f, 0.06f, 0.0f}},
        {CUT + LINE, {-0.44f, 0.02f, 0.44f, 0.02f, 0.032f, 0.032f}},
        {CUT + BOX, {0.00f, 0.38f, 0.26f, 0.15f, 0.07f, 0.0f}},
        {BOX, {0.00f, 0.38f, 0.20f, 0.09f, 0.03f, 0.0f}},
        {BOX, {0.00f, 0.04f, 0.075f, 0.11f, 0.04f, 0.0f}},
    },
    [ICON_PAUSE] = {
        {BOX, {-0.22f, 0.0f, 0.12f, 0.46f, 0.05f, 0.0f}},
        {BOX, {0.22f, 0.0f, 0.12f, 0.46f, 0.05f, 0.0f}},
    },
    [ICON_PLAY] = {
        {TRI, {-0.26f, -0.42f, -0.26f, 0.42f, 0.44f, 0.0f, 0.060f}},
    },
    [ICON_SKIP] = {
        {TRI, {-0.52f, -0.34f, -0.52f, 0.34f, -0.04f, 0.0f, 0.050f}},
        {TRI, {-0.02f, -0.34f, -0.02f, 0.34f, 0.46f, 0.0f, 0.050f}},
        {LINE, {0.60f, -0.34f, 0.60f, 0.34f, 0.060f, 0.060f}},
    },
    [ICON_YES] = {
        {LINE, {-0.42f, 0.06f, -0.12f, 0.36f, 0.090f, 0.090f}},
        {LINE, {-0.12f, 0.36f, 0.46f, -0.32f, 0.090f, 0.090f}},
    },
    [ICON_NO] = {
        {LINE, {-0.34f, -0.34f, 0.34f, 0.34f, 0.090f, 0.090f}},
        {LINE, {0.34f, -0.34f, -0.34f, 0.34f, 0.090f, 0.090f}},
    },
    [ICON_LEFT] = {   /* a menu's pages */
        {LINE, {0.18f, -0.42f, -0.22f, 0.0f, 0.090f, 0.090f}},
        {LINE, {-0.22f, 0.0f, 0.18f, 0.42f, 0.090f, 0.090f}},
    },
    [ICON_RIGHT] = {
        {LINE, {-0.18f, -0.42f, 0.22f, 0.0f, 0.090f, 0.090f}},
        {LINE, {0.22f, 0.0f, -0.18f, 0.42f, 0.090f, 0.090f}},
    },
    [ICON_SORT] = {   /* a menu's square: in order */
        {LINE, {-0.46f, -0.32f, 0.46f, -0.32f, 0.075f, 0.075f}},
        {LINE, {-0.46f, 0.00f, 0.18f, 0.00f, 0.075f, 0.075f}},
        {LINE, {-0.46f, 0.32f, -0.10f, 0.32f, 0.075f, 0.075f}},
    },
    [ICON_UP] = {
        {LINE, {-0.42f, 0.18f, 0.0f, -0.22f, 0.090f, 0.090f}},
        {LINE, {0.0f, -0.22f, 0.42f, 0.18f, 0.090f, 0.090f}},
    },
    [ICON_DOWN] = {
        {LINE, {-0.42f, -0.18f, 0.0f, 0.22f, 0.090f, 0.090f}},
        {LINE, {0.0f, 0.22f, 0.42f, -0.18f, 0.090f, 0.090f}},
    },
    [ICON_RESET] = {   /* as it was: round and back */
        {ARC, {0.0f, 0.04f, 0.42f, 0.075f, 0.0f, 270.0f}},
        {TRI, {-0.02f, -0.62f, -0.02f, -0.14f, 0.34f, -0.38f, 0.040f}},
    },
    [ICON_VIEW] = {   /* a camera, and her before it from behind */
        {BOX, {-0.20f, -0.02f, 0.44f, 0.32f, 0.10f, 0.0f}},
        {TRI, {0.30f, 0.00f, 0.62f, -0.22f, 0.62f, 0.22f, 0.060f}},
        {OVAL, {-0.38f, -0.48f, 0.19f, 0.19f, 0.0f}},
        {OVAL, {0.02f, -0.48f, 0.19f, 0.19f, 0.0f}},
        {CUT + OVAL, {-0.20f, -0.09f, 0.095f, 0.095f, 0.0f}},
        {CUT + LINE, {-0.20f, 0.13f, -0.20f, 0.18f, 0.115f, 0.150f}},
    },
    [ICON_GEAR] = {
        {BOX, {0.0f, 0.0f, 0.11f, 0.62f, 0.05f, 0.0f}},
        {BOX, {0.0f, 0.0f, 0.11f, 0.62f, 0.05f, 60.0f}},
        {BOX, {0.0f, 0.0f, 0.11f, 0.62f, 0.05f, 120.0f}},
        {OVAL, {0.0f, 0.0f, 0.44f, 0.44f, 0.0f}},
        {CUT + OVAL, {0.0f, 0.0f, 0.19f, 0.19f, 0.0f}},
    },
    [ICON_LIST] = {
        {LINE, {-0.44f, -0.32f, 0.44f, -0.32f, 0.075f, 0.075f}},
        {LINE, {-0.44f, 0.00f, 0.44f, 0.00f, 0.075f, 0.075f}},
        {LINE, {-0.44f, 0.32f, 0.44f, 0.32f, 0.075f, 0.075f}},
    },
    [ICON_THROW] = {   /* what is held, thrown */
        {OVAL, {0.42f, -0.40f, 0.20f, 0.20f, 0.0f}},
        {ARC, {0.42f, 0.52f, 0.92f, 0.055f, 186.0f, 246.0f}},
        {LINE, {-0.22f, 0.50f, -0.02f, 0.02f, 0.045f, 0.045f}},
        {LINE, {0.06f, 0.42f, 0.18f, 0.06f, 0.045f, 0.045f}},
    },
    [ICON_LOOK] = {   /* a closer look: an eye */
        {OVAL, {0.0f, 0.0f, 0.68f, 0.40f, 0.0f}},
        {CUT + OVAL, {0.0f, 0.0f, 0.54f, 0.28f, 0.0f}},
        {OVAL, {0.0f, 0.0f, 0.21f, 0.21f, 0.0f}},
        {CUT + OVAL, {0.07f, -0.07f, 0.065f, 0.065f, 0.0f}},
    },
    [ICON_HIDE] = {   /* a place to hide: down behind a screen */
        {BOX, {0.0f, -0.52f, 0.62f, 0.06f, 0.04f, 0.0f}},
        {LINE, {-0.46f, -0.44f, -0.54f, 0.58f, 0.090f, 0.130f}},
        {LINE, {0.46f, -0.44f, 0.54f, 0.58f, 0.090f, 0.130f}},
        {OVAL, {0.0f, -0.10f, 0.150f, 0.150f, 0.0f}},
        {LINE, {0.0f, 0.18f, 0.0f, 0.34f, 0.160f, 0.200f}},
        {LINE, {-0.20f, 0.52f, 0.20f, 0.52f, 0.090f, 0.090f}},
    },
    [ICON_DOOR] = {   /* a door ajar */
        {BOX, {0.0f, 0.0f, 0.46f, 0.68f, 0.05f, 0.0f}},
        {CUT + BOX, {0.0f, 0.08f, 0.35f, 0.66f, 0.02f, 0.0f}},
        {TRI, {-0.34f, -0.58f, 0.14f, -0.38f, 0.14f, 0.76f, 0.020f}},
        {TRI, {-0.34f, -0.58f, 0.14f, 0.76f, -0.34f, 0.60f, 0.020f}},
        {CUT + OVAL, {0.02f, 0.10f, 0.055f, 0.075f, 0.0f}},
        {LINE, {-0.62f, 0.66f, -0.42f, 0.66f, 0.040f, 0.040f}},
        {LINE, {0.42f, 0.66f, 0.62f, 0.66f, 0.040f, 0.040f}},
    },
    [ICON_LADDER] = {
        {LINE, {-0.28f, -0.68f, -0.28f, 0.68f, 0.070f, 0.070f}},
        {LINE, {0.28f, -0.68f, 0.28f, 0.68f, 0.070f, 0.070f}},
        {LINE, {-0.28f, -0.42f, 0.28f, -0.42f, 0.055f, 0.055f}},
        {LINE, {-0.28f, -0.14f, 0.28f, -0.14f, 0.055f, 0.055f}},
        {LINE, {-0.28f, 0.14f, 0.28f, 0.14f, 0.055f, 0.055f}},
        {LINE, {-0.28f, 0.42f, 0.28f, 0.42f, 0.055f, 0.055f}},
    },
    [ICON_GO] = {   /* go for it: a hand pointing */
        {LINE, {-0.06f, -0.16f, 0.64f, -0.16f, 0.100f, 0.085f}},
        {BOX, {-0.18f, 0.08f, 0.30f, 0.32f, 0.14f, 0.0f}},
        {LINE, {-0.16f, -0.18f, 0.06f, -0.46f, 0.100f, 0.080f}},
        {BOX, {-0.64f, 0.08f, 0.09f, 0.30f, 0.05f, 0.0f}},
    },
    [ICON_COME] = {   /* come back: round to here */
        {ARC, {0.02f, -0.02f, 0.38f, 0.085f, 180.0f, 360.0f}},
        {LINE, {0.40f, -0.02f, 0.40f, 0.42f, 0.085f, 0.085f}},
        {TRI, {-0.64f, -0.02f, -0.08f, -0.02f, -0.36f, 0.40f, 0.040f}},
    },
    [ICON_HEART] = {   /* praise */
        {OVAL, {-0.24f, -0.16f, 0.29f, 0.29f, 0.0f}},
        {OVAL, {0.24f, -0.16f, 0.29f, 0.29f, 0.0f}},
        {TRI, {-0.46f, 0.04f, 0.46f, 0.04f, 0.0f, 0.54f, 0.050f}},
        {BOX, {0.0f, -0.02f, 0.20f, 0.18f, 0.02f, 0.0f}},
    },
    [ICON_SIT] = {   /* stay: a dog sitting */
        {OVAL, {-0.20f, -0.42f, 0.21f, 0.18f, 0.0f}},
        {LINE, {-0.26f, -0.36f, -0.54f, -0.32f, 0.105f, 0.080f}},
        {TRI, {-0.20f, -0.52f, 0.02f, -0.46f, 0.00f, -0.76f, 0.030f}},
        {LINE, {-0.08f, -0.32f, 0.14f, 0.24f, 0.170f, 0.270f}},
        {LINE, {-0.17f, -0.10f, -0.20f, 0.56f, 0.120f, 0.075f}},
        {LINE, {-0.32f, 0.58f, -0.20f, 0.58f, 0.060f, 0.060f}},
        {OVAL, {0.18f, 0.36f, 0.27f, 0.28f, 0.0f}},
        {LINE, {0.00f, 0.58f, 0.26f, 0.58f, 0.060f, 0.060f}},
        {LINE, {0.38f, 0.56f, 0.64f, 0.34f, 0.070f, 0.045f}},
    },
    [ICON_SCOLD] = {   /* scold: a sharp word */
        {BOX, {0.0f, -0.12f, 0.60f, 0.42f, 0.18f, 0.0f}},
        {TRI, {-0.34f, 0.20f, 0.02f, 0.24f, -0.38f, 0.62f, 0.030f}},
        {CUT + LINE, {0.0f, -0.36f, 0.0f, -0.10f, 0.075f, 0.055f}},
        {CUT + OVAL, {0.0f, 0.10f, 0.075f, 0.075f, 0.0f}},
    },
    [ICON_DISC] = {{OVAL, {0.0f, 0.0f, 0.94f, 0.94f, 0.0f}}},
    [ICON_RING] = {{ARC, {0.0f, 0.0f, 0.92f, 0.028f, 0.0f, 360.0f}}},
};

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

static void turn(float *x, float *y, float degrees) {
    float t = degrees * 0.017453293f, c = cosf(t), s = sinf(t), u = *x * c + *y * s;

    *y = *y * c - *x * s;
    *x = u;
}

static float line_away(float px, float py, float x0, float y0, float x1, float y1, float *along) {
    float dx = x1 - x0, dy = y1 - y0, n = dx * dx + dy * dy;
    float t = n > 0.0f ? clampf(((px - x0) * dx + (py - y0) * dy) / n, 0.0f, 1.0f) : 0.0f;

    *along = t;
    return hypotf(px - x0 - dx * t, py - y0 - dy * t);
}

/* how far (x, y) is outside the shape (inside: below 0) */
static float away(const Shape *s, float x, float y) {
    const float *a = s->a;
    float t, d;
    int i;

    switch (s->kind & ~CUT) {
    case LINE:
        d = line_away(x, y, a[0], a[1], a[2], a[3], &t);
        return d - (a[4] + (a[5] - a[4]) * t);
    case ARC: {
        float at;

        x -= a[0];
        y -= a[1];
        at = atan2f(y, x) * 57.29578f;
        at = at < 0.0f ? at + 360.0f : at;
        if (at < a[4] || at > a[5]) {   /* (past its ends: round) */
            float e0 = a[4] * 0.017453293f, e1 = a[5] * 0.017453293f;

            return fminf(hypotf(x - cosf(e0) * a[2], y - sinf(e0) * a[2]), hypotf(x - cosf(e1) * a[2], y - sinf(e1) * a[2])) - a[3];
        }
        return fabsf(hypotf(x, y) - a[2]) - a[3];
    }
    case BOX: {
        float qx, qy;

        x -= a[0];
        y -= a[1];
        turn(&x, &y, a[5]);
        qx = fabsf(x) - a[2] + a[4];
        qy = fabsf(y) - a[3] + a[4];
        return hypotf(fmaxf(qx, 0.0f), fmaxf(qy, 0.0f)) + fminf(fmaxf(qx, qy), 0.0f) - a[4];
    }
    case OVAL: {
        float k0, k1;

        x -= a[0];
        y -= a[1];
        turn(&x, &y, a[4]);
        k0 = hypotf(x / a[2], y / a[3]);
        k1 = hypotf(x / (a[2] * a[2]), y / (a[3] * a[3]));
        return k1 > 0.0f ? k0 * (k0 - 1.0f) / k1 : -fminf(a[2], a[3]);
    }
    case TRI: {
        int in = 1, out = 1;

        d = 1e9f;
        for (i = 0; i < 3; i++) {
            float x0 = a[i * 2], y0 = a[i * 2 + 1], x1 = a[(i * 2 + 2) % 6], y1 = a[(i * 2 + 3) % 6];
            float side = (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0);

            in &= side >= 0.0f;
            out &= side <= 0.0f;
            d = fminf(d, line_away(x, y, x0, y0, x1, y1, &t));
        }
        return (in || out ? -d : d) - a[6];
    }
    }
    return 1e9f;
}

void touchicon_draw(int icon, uint8_t *rgba, int size) {
    const float px = 2.0f / (float)size;
    int x, y, i;

    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++, rgba += 4) {
            float fx = ((float)x + 0.5f) * px - 1.0f, fy = ((float)y + 0.5f) * px - 1.0f, d = 1e9f;

            for (i = 0; i < MOST && kIcons[icon][i].kind != END; i++) {
                float one = away(&kIcons[icon][i], fx, fy);

                d = kIcons[icon][i].kind & CUT ? fmaxf(d, -one) : fminf(d, one);
            }
            rgba[0] = rgba[1] = rgba[2] = 255;
            rgba[3] = (uint8_t)(clampf(0.5f - d / px, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }
}
