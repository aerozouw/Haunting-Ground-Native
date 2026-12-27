/* Touch controls (EXPERIMENTAL, the Android port): fingers played as the pad.
 *
 *   left half      a stick where the finger lands (walk); its place shown while held
 *   right half     the buttons, each showing what it does; a tap beside them is the action
 *                  a push there turns the view, while it is the one over her shoulder
 *   the paw        Hewie: a tap calls him to her (the right stick pulled down), a push from it is the
 *                  right stick's gesture that way; held still a moment, then let go: R3 (stay)
 *
 * Playing is what is taken to go on: the play buttons are there unless a screen of the game's says,
 * each frame it is up, which of its own buttons it answers to (touch_menu). (Up to v0.4 the
 * program guessed from the story's `in-play` flag, which is off once the opening is over: a menu's
 * buttons all through the game, and none to open a door with.)
 * Nothing is shown or read until the screen is first touched (on Android: shown from the start). */
#ifndef TOUCH_H
#define TOUCH_H

#include "platform.h"

void touch_open(void);
void touch_event(const SDL_Event *e, Input *in);
/* the fingers' held keys added to the pad's, and the stick */
void touch_poll(Input *in, bool *held);
void touch_draw(int w, int h);
/* how far fingers went beside the buttons - or from one held, the run's say - since last asked, in
 * screen heights: looking about (scripts/shoulder.fs) */
void touch_look(float *dx, float *dy);
/* a tick begins (what the scripts told lasts by ticks: a slow or a waiting picture forgets nothing);
 * paused: the game held, a menu up */
void touch_ticked(int paused);
/* a picture was put on the screen: what the rate shown is counted from */
void touch_shown(void);

/* ---- told by the scripts (each said again every frame, else forgotten) ---- */
/* a screen is up: the buttons it answers to (scripts/touch.fs has the same) */
enum {
    MENU_OK = 1, MENU_BACK = 2, MENU_PAGES = 4, MENU_SORT = 8, MENU_RESET = 0x10, MENU_SETTINGS = 0x20,
    MENU_RESUME = 0x40, MENU_LIST = 0x80, MENU_DONE = 0x100, MENU_SKIP = 0x200, MENU_ACT = 0x400,
    MENU_ARROWS = 0x800, MENU_START_SKIPS = 0x1000,
    MENU_NOTHING = 0x8000
};
void touch_menu(int bits);
/* what the action button would do here */
enum { NEAR_NOTHING, NEAR_THING, NEAR_LOOK, NEAR_HIDE, NEAR_DOOR, NEAR_LADDER };
void touch_near(int what);
/* what else she can do now (not told: all of it) */
enum { CAN_THROW = 1, CAN_COMMAND = 2, CAN_SET_DOWN = 4 };
void touch_can(int bits);
/* ---- told by the program, each picture: a scene is on (the buttons faint); its movie may be paused ---- */
enum { SCENE_NONE, SCENE_ON, SCENE_MOVIE };
void touch_scene(int scene);

/* (tests) a button for this key shown now; what was told forgotten */
bool touch_shows(SDL_Scancode key);
void touch_forget(void);

#endif
