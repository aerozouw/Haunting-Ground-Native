/* The touch buttons' pictures: drawn by the program (touchicons.c), white on nothing. */
#ifndef TOUCHICONS_H
#define TOUCHICONS_H

#include <stdint.h>

enum {
    ICON_HAND, ICON_RUN, ICON_KICK, ICON_CROUCH, ICON_BACK, ICON_DROP, ICON_PAW, ICON_BAG,   /* playing */
    ICON_PAUSE, ICON_PLAY, ICON_SKIP,
    ICON_YES, ICON_NO, ICON_LEFT, ICON_RIGHT, ICON_SORT,   /* a menu, a question */
    ICON_DISC, ICON_RING,                                  /* a button's ground and edge */
    ICON_COUNT
};

/* the icon into size x size RGBA */
void touchicon_draw(int icon, uint8_t *rgba, int size);

#endif
