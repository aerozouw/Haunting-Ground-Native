\ scenetour.fs - the picture check's round of every cutscene (main.c check_picture; an aid for the
\ Android port, not the game's): each room's scenes one after another, each shot held still near its
\ start and at its middle till the check says whether the room is seen - and if not, whether another
\ way of drawing it shows it. Their movies and sounds are left out, and the characters who aren't
\ in the room. The log has each shot lost and the totals; the way that did best is kept for the
\ next plays (check-total). Started by `scene-tour` (game.fs) before
\ the title's first frame (--eval).
IN: scenetour
USING: engine facts game-state actors messages common rooms story.strings ;

$110 constant #tour-rooms
300 constant most-ticks   \ (a check that never ends - nothing drawn: given up)

enum: tour-stage  to-room to-scene to-ready to-shot in-check finished ;

state: tour-state
  cell field stage
  cell field at-room
  cell field str        \ the room's string looked at
  cell field frame      \ the scene's frame shown
  cell field from       \ its shot's first one
  cell field half       \ 0 near the shot's start, 1 at its middle
  cell field waited
end-state

: folder ( -- addr len )  str @ at-room @ room-string ;
: shot-end ( frame -- frame' )   \ (one past the shot's last)
    dup cutscene-shot-at  begin  over cutscene-length <  2 pick cutscene-shot-at 2 pick = and while  swap 1+ swap  repeat  drop ;
: show ( frame -- )  dup frame !  cutscene-frame!  cutscene-run  cutscene-update ;
: next-room ( -- )
    begin  1 at-room +!  at-room @ #tour-rooms >= if  check-total  finished stage !  exit  then
        at-room @ room-exists?  0 at-room @ room-string nip 0<> and  until
    -1 str !  to-scene stage ! ;
: has-scene? ( -- flag )   \ (a room without one isn't loaded)
    str @ >r  false  0 str !  begin  folder dup while  scene-folder? if  drop true  then  1 str +!  repeat  2drop  r> str ! ;
: next-scene ( -- )
    str @ 0< if
        has-scene? 0= if  to-room stage !  exit  then
        at-room @ room  0 str !  exit   \ (its things are there from the next tick)
    then
    folder dup 0= if  2drop  to-room stage !  exit  then
    scene-folder? if  folder cutscene-load if  0 frame !  to-ready stage !  cutscene-go exit  then  then
    1 str +! ;
: scene-over ( -- )  cutscene-end  1 str +!  to-scene stage ! ;
: next-shot ( -- )
    begin  frame @ cutscene-length >= if  scene-over exit  then
        frame @ cutscene-shot-at 0< while  1 frame +!  repeat   \ (between shots)
    frame @ from !  0 half !
    frame @ 2 + frame @ shot-end 1- min show  check-view  0 waited !  in-check stage ! ;
: checked ( -- )
    1 waited +!  frame @ show
    check-state 0= waited @ most-ticks < and if  exit  then
    folder from @ cutscene-shot-at check-tally
    from @ shot-end {: past :}
    half @ 0= past from @ - 12 > and if
        1 half !  past from @ + 2/ show  check-view  0 waited !  exit
    then
    past frame !  to-shot stage ! ;

behaviour touring
  on spawned ( -- )  self subscribe tick  -1 at-room !  to-room stage ! ;
  on tick ( -- )
      stage @ case
          to-room of  next-room  endof
          to-scene of  next-scene  endof
          to-ready of  cutscene-run  cutscene-status 3 = if  to-shot stage !  then  endof
          to-shot of  next-shot  endof
          in-check of  checked  endof
      endcase ;
end-behaviour

\ (the title out of the way, by name, and no new game begun: the rooms hers, the story not running)
: tour-spawn ( -- id )
    s" opening" actor-named dup 0< if  drop  else  kill  then
    touring tour-state s" scenetour" spawn ;
