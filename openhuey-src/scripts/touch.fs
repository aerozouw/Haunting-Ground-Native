\ touch.fs - what a screen of the game's tells the touch buttons (the Android port; src/platform/touch.h
\ has the same numbers). A screen that is up says each frame which buttons it answers to -
\ `ok-button back-button or touch-menu` - and those are shown, and no others; nobody saying, she is
\ being played, with her own buttons. `touch-near` (story/kit.fs) is what the action button does
\ here, `touch-can` (fiona.fs) what else she can do now. Without a touch screen nothing comes of it.
IN: touch
USING: engine ;

1 constant ok-button          \ the cross
2 constant back-button        \ the triangle
4 constant page-buttons       \ L1 and R1
8 constant sort-button        \ the square, putting in order
$10 constant reset-button     \ the square, putting back
$20 constant settings-button  \ the circle, to OpenHuey's settings
$40 constant resume-button    \ Start, going on
$80 constant list-button      \ Select
$100 constant done-button     \ Start, finishing
$200 constant skip-button     \ the triangle, skipping
$400 constant act-button      \ the circle, where the cross isn't read
$800 constant arrow-buttons
$1000 constant start-skips    \ Start, skipping
$2000 constant scene-buttons  \ (a scene playing: Start pauses it, skip-key skips it at once)
$8000 constant no-buttons     \ (up, but answering to none)

ok-button arrow-buttons or constant pick-buttons
pick-buttons back-button or constant list-buttons   \ (a list: up / down, pick, back)

enum: near-what  near-nothing near-thing near-look near-hide near-door near-ladder ;
1 constant can-throw   2 constant can-command   4 constant can-set-down
