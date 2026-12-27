\ Hewie as the story brings him in: a new game sends him off (part-from-fiona) and later only puts him
\ in the room and starts him afresh (castle-2f-3's attack lesson: `hewie-place`, `activate`) - never
\ `join-fiona`, which only a loaded save, free-play and the console use. Headless:
\   build/openhuey-src/openhuey --test openhuey-src/tests/hewie/test_story_entry.fs
IN: test-story-entry
USING: tester engine game-state actors messages common facts room-names game hewie.state hewie.body hewie.model flag-names hewie-names debug ;

: his@ ( xt -- x )  hewie enter  execute  leave-actor ;
: action ( -- n )  [: his-action @ ;] his@ ;
: takes? ( n a -- flag )  swap 0 ?do  game-tick  dup action = if  drop true unloop exit  then  loop  drop false ;
: leaves? ( n a -- flag )  swap 0 ?do  game-tick  dup action <> if  drop true unloop exit  then  loop  drop false ;
1 seed !
5 run-frames  $10 debug:room!  10 run-frames
0 fiona send costume   world-held state-flag-clear  1 run-frames

testing sent off as the game starts: no body - but the scenes still find him (Cutscene_KindSlot: by his id, in the game or not)
hewie send part-from-fiona  3 run-frames
T{ hewie body?  1 cast-model  [: his-model @ ;] his@ = -> 0 -1 }T

testing put in her room by the story and started afresh, as the attack lesson does: a mind of his own
room-id fiona body-tri 2 hewie send hewie-place  hewie send activate  hewie-commandable state-flag-set  5 run-frames
T{ hewie body?  [: his-mood-act @ 0<> ;] his@ -> -1 -1 }T
T{ 1 cast-model  [: his-model @ ;] his@ = -> -1 }T
testing ... called ("come back"), he heeds it and comes
come-back-cmd -1 0 0 0 hewie send command   \ (as she gives it, on her gesture's key frame)
T{ 200 heard-her-act takes? -> -1 }T
T{ 200 come-back-act takes? -> -1 }T
testing ... left to himself he does one thing after another
variable seen  variable last  -1 last !
: watch ( n -- )  0 ?do  game-tick  action last @ <> if  action last !  1 seen +!  then  loop ;
0 seen !  1200 watch
T{ seen @ 3 >= -> -1 }T
testing taken by a script before he is in the game, then put there and started (the lesson's order): held till it lets go
hewie send part-from-fiona  -1 hewie send scripted  hewie send activate
room-id fiona body-tri 0 hewie send hewie-place  90 run-frames
T{ hewie body?  action  [: his-busy @ 0<> ;] his@ -> -1 choose-act -1 }T
0 hewie send scripted
T{ 200 choose-act leaves? -> -1 }T
test-summary
