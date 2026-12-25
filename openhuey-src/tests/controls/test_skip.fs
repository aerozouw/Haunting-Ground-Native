\ The phone's own button that skips a scene at one tap (scripts/pause.fs skip-now; touch.fs
\ scene-buttons): there only while a scene's movie plays and may be paused, and gone after. Headless,
\ no disc needed - the scene is made up (its movie and cutscene said to be on).
\   build/openhuey-src/openhuey --test openhuey-src/tests/controls/test_skip.fs
IN: test-skip
USING: tester engine touch game-state facts actors flag-names game debug pause ;

: paused ( xt -- x )  game:pause enter  execute  leave-actor ;
: now-told ( -- )  touch-forget  2 run-frames ;
world-held state-flag-clear  no-pause state-flag-clear
testing in play: no skip button
T{ now-told  skip-key touch-shows?  key: C touch-shows? -> 0 -1 }T
testing a scene playing: skip and pause, none of hers
T{ touch-forget  scene-buttons touch-menu  skip-key touch-shows?  key: Return touch-shows?  key: C touch-shows? -> -1 -1 0 }T
testing skipped at once: from closed straight to skipping, no lines, the flag set once it is dark
T{ [: skip-now  stage @ skipping =  at-once @ ;] paused -> -1 -1 }T
T{ movie-skipped state-flag-clear  7 run-frames  movie-skipped state-flag? -> -1 }T
testing its buttons gone meanwhile; shut by the scene's end (pause-wanted), nothing left of it
T{ now-told  skip-key touch-shows?  key: C touch-shows? -> 0 0 }T
T{ pause-wanted state-flag-set  2 run-frames  [: stage @ closed =  at-once @ ;] paused  now-told  key: C touch-shows? -> -1 0 -1 }T
movie-skipped state-flag-clear
test-summary
