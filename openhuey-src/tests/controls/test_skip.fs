\ The phone's own button that skips a scene at one tap (scripts/pause.fs skip-now; touch.c shows it
\ while a scene is on, main.c scene_skip ends one whose script doesn't take it). Headless, no disc
\ needed - no scene plays here (its movie can't be made up), so what the tap does once taken.
\   build/openhuey-src/openhuey --test openhuey-src/tests/controls/test_skip.fs
IN: test-skip
USING: tester engine touch game-state facts actors flag-names game debug pause ;

: paused ( xt -- x )  game:pause enter  execute  leave-actor ;
world-held state-flag-clear  no-pause state-flag-clear
testing in play: no skip button
T{ touch-forget  2 run-frames  skip-key touch-shows?  key: C touch-shows? -> 0 -1 }T
testing skipped at once: from closed straight to skipping, no lines, the flag set once it is dark
T{ [: skip-now  stage @ skipping =  at-once @ ;] paused -> -1 -1 }T
T{ movie-skipped state-flag-clear  7 run-frames  movie-skipped state-flag? -> -1 }T
testing shut by the scene's end (pause-wanted), nothing left of it
T{ pause-wanted state-flag-set  2 run-frames  [: stage @ closed =  at-once @ ;] paused -> -1 0 }T
movie-skipped state-flag-clear
test-summary
