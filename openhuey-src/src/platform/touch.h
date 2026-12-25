/* Touch controls (EXPERIMENTAL, the Android port): fingers played as the pad.
 *
 *   left half      a stick where the finger lands (walk); its place shown while held
 *   right half     the buttons, each showing what it does; a tap beside them is the action, a swipe
 *                  beside them the right stick's gesture (Hewie's commands)
 *
 * The buttons are those that do something now: playing, in a menu or asked something, in a movie.
 * Nothing is shown or read until the screen is first touched (on Android: shown from the start). */
#ifndef TOUCH_H
#define TOUCH_H

#include "platform.h"

void touch_open(void);
void touch_event(const SDL_Event *e, Input *in);
/* the fingers' held keys added to the pad's, and the stick */
void touch_poll(Input *in, bool *held);
void touch_draw(int w, int h);
/* a picture was put on the screen: what the rate shown is counted from */
void touch_shown(void);
/* what is going on, for the buttons (each picture) */
enum { TOUCH_PLAY, TOUCH_MENU, TOUCH_MOVIE, TOUCH_MOVIE_PAUSED };
void touch_mode(int mode);

#endif
