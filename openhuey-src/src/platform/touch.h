/* Touch controls (EXPERIMENTAL, the Android port): fingers played as the pad.
 *
 *   left half      a stick where the finger lands (walk); its place shown while held
 *   right half     buttons (circle, cross, square, triangle); a tap beside them is circle (the
 *                  action), a swipe beside them the right stick's gesture (Hewie's commands)
 *   along the top  L1, select (the menu), start, R3, R1
 *
 * Nothing is shown or read until the screen is first touched (on Android: shown from the start). */
#ifndef TOUCH_H
#define TOUCH_H

#include "platform.h"

void touch_open(void);
void touch_event(const SDL_Event *e, Input *in);
/* the fingers' held keys added to the pad's, and the stick */
void touch_poll(Input *in, bool *held);
void touch_draw(int w, int h);

#endif
