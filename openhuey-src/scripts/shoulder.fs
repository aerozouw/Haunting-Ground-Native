\ shoulder.fs - the game from behind Fiona's shoulder instead of the original's fixed shots (not the
\ original's; the Android port's, off till asked for: the button by the pause, F14, or the settings).
\ The mods' camera (docs/modding.md) carried behind her: a finger beside the buttons - or the arrows,
\ the pad's cross - turns it, and left alone it comes round behind her as she goes. The room's walls and
\ doors keep it in (room-reach). The director goes on unseen, for the story asks for its sets;
\ whatever isn't her walking about - a scene, an event's shot, somebody else followed, a hiding
\ place, Hewie's run - has the game's own shot, and she walks by whichever is seen.
IN: shoulder
USING: engine actors messages facts flag-names keys common vectors ;

2e fconstant ball               \ what keeps off the walls: more than the near plane's corners are away
1e fconstant nearest            \ (the near plane: the game's own in a room)
4.5e fconstant aside            \ how far to her right
1e fconstant over-her           \ and above her head's middle
1.0471976e fconstant view-angle \ (60 degrees up and down)
-0.12e fconstant level          \ the way it looks left alone: a little down
-1.1e fconstant lowest   0.8e fconstant highest
2.8e fconstant finger-turn      \ radians a finger's way as long as the screen is high
0.05e fconstant key-turn        \ radians a frame an arrow is held
30 constant left-alone          \ frames after the last look before it turns by itself
0.045e fconstant come-round     \ how fast it does (radians a frame at most)

state: shoulder-state
  cell field had                 \ it had the view last frame
  cell field since-look
  1 floats field yaw   1 floats field pitch
  1 floats field head            \ her head's height over her feet, eased (her steps don't shake it)
  1 floats field feet            \ her feet's height, eased (stairs)
  1 floats field feet-drawn      \ ... when her head was last drawn
  1 floats field away-now   1 floats field aside-now   \ as far as the walls let it, eased back out
  1 floats field was-x   1 floats field was-z
end-state

: on? ( -- flag )  gfx gfx.third-person l@ 0<> ;
: cam ( -- addr )  mod-camera ;
: clamp-to ( F: x lo hi -- x' )  frot fmin fmax ;
: eased ( addr -- ) ( F: goal k -- )  {: a F: goal k :}  a f@  goal a f@ f- k f* f+  a f! ;
: hers? ( -- flag )   \ she is there, walked by the player and followed
    on? 0= if  false exit  then
    fiona-id dup 0< if  drop false exit  then  body? 0= if  false exit  then
    cam-started?  cam-followed fiona-id = and  fiona-hidden state-flag? 0= and  hewie-played? 0= and ;

: behind-her ( -- ) ( F: -- yaw )  pi fiona-id body-yaw f- ;   \ (she faces x by sin, z by +cos; the camera z by -cos)
: head-now ( F: -- h )   \ (her head as last drawn lags her feet)
    fiona-id body-head v.y sf@  feet-drawn f@ f-  4e 24e clamp-to ;
: start-behind ( -- )
    behind-her yaw f!  level pitch f!  0 since-look !
    fiona-id body-at {: b :}  b v.y sf@ fdup feet f! feet-drawn f!  head-now head f!
    b v.x sf@ was-x f!  b v.z sf@ was-z f!  1e6 away-now f!  1e6 aside-now f! ;

: turn-by ( F: dx dy -- )
    fover fabs fover fabs f+ f0> if  0 since-look !  then
    pitch f@ fswap f-  lowest highest clamp-to pitch f!
    yaw f@ f+ angle-wrap yaw f! ;
: look ( F: dx dy -- )   \ (a finger's way, in screen heights)
    1 since-look +!
    finger-turn gfx gfx.look-speed sf@ f* {: F: x y k :}  x k f*  y k f*  turn-by
    0e  key: Right key-down? if  key-turn f+  then  key: Left key-down? if  key-turn f-  then
    0e  key: Down key-down? if  key-turn f+  then  key: Up key-down? if  key-turn f-  then  turn-by ;
: follow ( -- )   \ left alone while she goes: round behind her - not when she comes toward it
    fiona-id body-at {: b :}
    b v.x sf@ was-x f@ f-  b v.z sf@ was-z f@ f-  vlen 0.15e f>
    b v.x sf@ was-x f!  b v.z sf@ was-z f!
    since-look @ left-alone > and if
        yaw f@  behind-her yaw f@ f- angle-wrap fsin come-round f* f+  angle-wrap yaw f!
        pitch level 0.04e eased
    then ;

fvariable px  fvariable py  fvariable pz     \ over her head
fvariable sx  fvariable sy  fvariable sz     \ ... and to the right of it
: let-out ( addr -- ) ( F: far -- )   \ in at once, out by and by
    {: a F: far :}  far a f@ f< if  far a f!  else  a far 0.12e eased  then ;
: place ( -- )
    fiona-id body-at {: b :}  gfx gfx.third-distance sf@ {: F: want :}
    head head-now 0.15e eased  b v.y sf@ feet-drawn f!
    b v.y sf@ feet f@ f- fabs 12e f> if  b v.y sf@ feet f!  else  feet b v.y sf@ 0.4e eased  then
    b v.x sf@ px f!  feet f@ head f@ f+ over-her f+ py f!  b v.z sf@ pz f!
    yaw f@ fcos yaw f@ fsin {: F: rx rz :}
    aside-now  px f@ py f@ pz f@  px f@ rx aside f* f+  py f@  pz f@ rz aside f* f+  ball room-reach  let-out
    px f@ rx aside-now f@ f* f+ sx f!  py f@ sy f!  pz f@ rz aside-now f@ f* f+ sz f!
    yaw f@ fsin pitch f@ fcos f*  pitch f@ fsin  yaw f@ fcos pitch f@ fcos f* fnegate {: F: dx dy dz :}
    away-now  sx f@ sy f@ sz f@  sx f@ dx want f* f-  sy f@ dy want f* f-  sz f@ dz want f* f-  ball room-reach  let-out
    away-now f@ {: F: d :}
    sx f@ dx d f* f- cam cam.x sf!  sy f@ dy d f* f- cam cam.y sf!  sz f@ dz d f* f- cam cam.z sf!
    yaw f@ cam cam.yaw sf!  pitch f@ cam cam.pitch sf!
    view-angle cam cam.fov sf!  nearest cam cam.near sf!  camera cam.far sf@ cam cam.far sf! ;

: frame ( -- )
    key: F14 key-pressed? if  on? 0= 1 and gfx gfx.third-person l!  graphics:keep-settings  then
    touch-look {: F: dx dy :}
    hers? dup mod-camera!  mod-camera? and {: now :}   \ (mod-camera?: not while a scene or a shot has it)
    now had @ <> if  broadcast camera-cut  then        \ (the stick held goes on by the view it was pushed in)
    now if
        had @ if  dx dy look  follow  mod-camera-moves  else  start-behind  then  place
    then
    now had ! ;

behaviour carried
  on spawned ( -- )  0 had !  self subscribe frame-end  self subscribe arrived ;
  on arrived ( room exit -- )  2drop  0 had ! ;   \ (a new room: behind her again)
  on frame-end ( -- )  frame ;                    \ (after everyone has moved)
end-behaviour

: shoulder-spawn ( -- id )  carried shoulder-state s" shoulder" spawn ;
