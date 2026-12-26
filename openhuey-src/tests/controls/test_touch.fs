\ The touch buttons (scripts/touch.fs, src/platform/touch.c): playing has hers, the action button
\ always - whatever the story's flags - and each screen its own. Headless, no disc needed:
\   build/openhuey-src/openhuey --test openhuey-src/tests/controls/test_touch.fs
IN: test-touch
USING: tester engine touch game-state facts actors messages flag-names game debug subscreen.state story.kit fiona items items.names ;

: press-key ( key -- )  dup true key-hold  game-tick  false key-hold  game-tick ;
: now-told ( -- )  touch-forget  2 run-frames ;
: act? ( -- flag )  key: C touch-shows? ;      \ (the action)
: play? ( -- flag )  act?  key: X touch-shows? and  key: Z touch-shows? and  key: Q touch-shows? and  key: E touch-shows? and
    key: Tab touch-shows? and  key: Return touch-shows? and ;

testing playing with the story's in-play off, as it is once the opening is over (v0.4: a menu's buttons, no action)
T{ in-play state-flag-clear  now-told  play? -> -1 }T
testing playing with in-play on
T{ in-play state-flag-set  now-told  play?  in-play state-flag-clear -> -1 }T
testing nothing told at all: all of hers
T{ touch-forget  play?  key: F touch-shows? -> -1 -1 }T

testing the view's button, for her alone: not on a screen of the game's
T{ touch-forget  key: F14 touch-shows?  list-buttons touch-menu  key: F14 touch-shows? -> -1 0 }T

testing a message to read leaves her buttons; a choice has its own
T{ touch-forget  act? -> -1 }T
T{ list-buttons touch-menu  key: X touch-shows?  key: V touch-shows?  key: Down touch-shows?  act? -> -1 -1 -1 0 }T

testing Hewie's button only while he is hers to command, the throw only with a thing to throw
T{ 0 touch-can  touch-forget  0 touch-can  key: F touch-shows?  key: V touch-shows?  play? -> 0 0 -1 }T
T{ can-command can-throw or touch-can  key: F touch-shows?  key: V touch-shows? -> -1 -1 }T

world-held state-flag-clear
testing the pause: Start and Select both there (without them there is no way out of it), then back to play
T{ key: Return press-key  7 run-frames  now-told  key: Return touch-shows?  key: Tab touch-shows?  act? -> -1 -1 0 }T
T{ key: Tab press-key  now-told  key: X touch-shows?  key: Up touch-shows?  key: Tab touch-shows? -> -1 -1 0 }T
T{ key: Down press-key  key: X press-key  now-told  key: X touch-shows?  key: V touch-shows? -> -1 -1 }T
T{ key: V press-key  now-told  key: Return touch-shows? -> -1 }T
T{ key: Return press-key  7 run-frames  now-told  play? -> -1 }T

testing the menu's pages: each its own keys
: menu's ( xt -- )  game:subscreen enter  execute  leave-actor ;
: open-on ( pg -- )  [: up stage !  on-page mode !  -1 the-menu !  page ! ;] menu's  1 pause!  now-told ;
: shows ( key -- flag )  touch-shows? ;
T{ pg-items open-on  key: X shows  key: V shows  key: Q shows  key: E shows  key: Z shows  key: C shows -> -1 -1 -1 -1 -1 0 }T
T{ pg-files open-on  key: X shows  key: V shows  key: Z shows  key: Left shows -> 0 -1 0 -1 }T
T{ pg-options open-on  key: X shows  key: Z shows  key: C shows -> -1 -1 -1 }T   \ (circle: the settings)
T{ [: shut stage ! ;] menu's  0 pause!  now-told  play? -> -1 }T
testing what the action button does here: her own ways, and what the room offers
placing place-state s" here" spawn constant here
: near ( could offer when msg -- what )
    [: offer-msg !  offer-when !  offer-xt !  could-now !  near-now ;]  here enter  execute  leave-actor ;
scene-locked state-flag-clear
T{ -1 0 0 0 near  2 0 0 0 near  ladder-could 1+ 0 0 0 near  strain-could 0 0 0 near -> near-nothing near-door near-ladder near-nothing }T
T{ 2 ' noop unhurried 0 near  -1 ' noop calm-only 0 near  -1 ' noop hiding-spot 0 near -> near-thing near-look near-hide }T
T{ -1 0 0 $8016 near  -1 0 0 0 near -> near-look near-nothing }T
testing what she holds, and Hewie hers to command
: hers ( item -- f-key v-key )
    throw-slot 4 * progress pr.equipped + l!  touch-forget  [: buttons-told ;] game:fiona enter execute leave-actor
    key: F touch-shows?  key: V touch-shows? ;
hewie-commandable state-flag-clear  fiona-occupied state-flag-clear
T{ -1 hers  ball hers  magnesia hers -> 0 0  0 -1  0 -1 }T
hewie-commandable state-flag-set
T{ -1 hers -> -1 0 }T
hewie-commandable state-flag-clear
test-summary
