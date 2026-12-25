\ subscreen/saving.fs - the save slots (the scripts' mode 1: a save point - the story's shared
\ actions $84 / $85 ask first; src/game/subscreen.c SubScreen_StateSave, memcard.c's save screen):
\ the eight slots listed - each its place and the time played, or empty; the arrows choose, the
\ cross saves there (a used one asked first: write over it?), the triangle leaves. Saved, it
\ says so a moment and the menu closes. (The original's memory card screens are its own; this is
\ hga's: its saves are files - saves.fs.)
IN: subscreen.saving
USING: engine actors messages keys common saves ps2-screen subscreen.state subscreen.art subscreen.input ;

\ where a save is made (D_00412800: room, map -> its place's name, the menu's messages $300..;
\ none known: "No Data")
create places
    $21 , 3 , $300 ,  $32 , 3 , $300 ,  $F , 2 , $301 ,  $1A , 2 , $302 ,  $1C , 2 , $303 ,
    $7 , 2 , $304 ,  $5C , 2 , $305 ,  $6F , 1 , $306 ,  $62 , 2 , $307 ,  $54 , 1 , $308 ,
    $69 , 2 , $309 ,  $54 , 3 , $30A ,  $40 , 1 , $30B ,  $40 , 2 , $30C ,  $106 , 0 , $30D ,
    $C1 , 1 , $30E ,  $C5 , 7 , $30F ,  $C6 , 7 , $30F ,  $9B , 1 , $310 ,  $8D , 1 , $311 ,
    $85 , 0 , $312 ,  $88 , 1 , $313 ,  $91 , 1 , $314 ,
23 constant #places
$85 constant no-data
: place ( i -- addr )  3 cells * places + ;
: place-of ( room map -- msg )   \ (the room and map both; else the room's first)
    {: room map :}
    #places 0 do  i place @ room =  i place cell+ @ map = and if  i place 2 cells + @ unloop exit  then  loop
    #places 0 do  i place @ room = if  i place 2 cells + @ unloop exit  then  loop
    no-data ;

\ the time played as hh:mm:ss
create clock 8 allot
: clock$ ( frames -- addr len )
    30 /  dup 3600 / 99 min clock two-digits  [char] : clock 2 + c!
    dup 60 / 60 mod clock 3 + two-digits  [char] : clock 5 + c!  60 mod clock 6 + two-digits  clock 8 ;

: start-saving ( -- )  0 save-at !  0 save-step !  0 save-t ! ;
: write-here ( -- )   \ (her room and map: where it is made)
    2 save-step !  save-at @  room-id her-map @ place-of  saves-id send save-to-slot ;
: saving-keys ( -- )
    save-step @ case
        0 of
            up? if  save-at @ 1- #slots wrap save-at !  se-cursor  then
            down? if  save-at @ 1+ #slots wrap save-at !  se-cursor  then
            confirm? if  se-decide  save-at @ slot-used? if  0 save-yes !  1 save-step !  else  write-here  then  then
            back? if  se-cancel  close-menu  then  endof
        1 of
            left? right? or up? or down? or if  save-yes @ 0= save-yes !  se-cursor  then
            confirm? if  save-yes @ if  se-decide  write-here  else  se-cancel  0 save-step !  then  then
            back? if  se-cancel  0 save-step !  then  endof
        3 of  1 save-t +!  save-t @ 60 >=  confirm? or if  close-menu  then  endof
    endcase ;
: saved-now ( -- )  3 save-step !  0 save-t !  se-saved ;   \ (saves.fs answers: it is written - BootCard_StateSave's 18: menu sound $D)

\ its own box: nearly black, whatever the room behind, a thin gold edge; the words light on it, the
\ chosen one gold (the original's memory card screens are full ones; dark words on the room itself
\ could not be read)
: slab ( x y w h rgba -- )   \ a plain box in the PS2's units, faded in with the menu
    {: x y w h rgba :}
    art-layer  x sx  y sy  w sw  h sy  rgba $FF and openness @ * 128 / $FF min  rgba $FFFFFF00 and or  ui-rect ;
: card ( x y w h -- )
    {: x y w h :}
    art-layer  0 0 screen-size  $70 openness @ * 128 /  ui-rect   \ (the room dimmed)
    x 2 - y 2 - w 4 + h 4 + $8C6E3CFF slab  x y w h $0C0908FF slab ;
: lit-in ( addr len x y rgb -- )   \ x y: the window's
    {: a n x y rgb :}  word-layer a n x y  rgb 8 lshift $FF or  scale box-ink ui-text-in  word-layer added $80 fix ui-blend ;
: lit ( addr len x y chosen? -- )  {: a n x y c :}  a n  x sx  y sy  c if  $FFD890  else  $D8CCB8  then  lit-in ;
: lit-centred ( addr len x y rgb -- )  {: a n x y rgb :}  a n  x sx  a n scale text-width 2/ -  y sy  rgb lit-in ;

: slot-line ( i -- )
    {: i | y :}  i 22 * $78 + to y
    i save-at @ = if  $4A y 1- $16C $15 $8C641E70 slab  then
    i 1+ n>s  $50 y  i save-at @ = lit
    i slot-used? if
        i slot-place@ menu-line  $6C y  i save-at @ = lit
        i slot-frames@ clock$  $164 y  i save-at @ = lit
    else  s" - empty -"  $6C y  i save-at @ = lit  then ;
: saving-view ( -- )
    $3C $38 $188 $15C card
    s" Save the game" $100 $48 $FFD890 lit-centred
    #slots 0 do  i slot-line  loop
    save-step @ case
        0 of  s" Choose where to save" $100 $144 $A89C88 lit-centred  endof
        1 of  s" Write over this save?" $100 $15A $FFD890 lit-centred
              s" Yes" $D0 $174 save-yes @ lit  s" No" $118 $174 save-yes @ 0= lit  endof
        2 of  s" Saving..." $100 $15A $FFD890 lit-centred  endof
        3 of  s" Saved." $100 $15A $FFD890 lit-centred  endof
    endcase ;

\ ---- the clear-data save (the ending's last, the scripts' mode 9: SubScreen_StateSave with the card
\ hidden - memcard.c's BootCard_StateSave writes the system data alone, no save slot): keep the clear
\ data? Yes, the system data written (saves.fs), "Saved."; no, quit without saving? Yes, shut - the
\ clear's unlocks not written now; no, asked again. (The original asks which memory card, or none:
\ ours are files - one place.) ----
10 constant clear-asked   11 constant quit-asked
: start-clear-save ( -- )  clear-asked save-step !  -1 save-yes !  0 save-t ! ;
: kept ( keep? -- )  saves-id send keep-system ;
: yes-no ( -- )  left? right? or up? or down? or if  save-yes @ 0= save-yes !  se-cursor  then ;
: ask-again ( -- )  se-cancel  clear-asked save-step !  -1 save-yes ! ;
: clear-keys ( -- )
    save-step @ case
        clear-asked of  yes-no
            confirm? if  se-decide  save-yes @ if  2 save-step !  true kept  else  quit-asked save-step !  0 save-yes !  then  then
            back? if  se-cancel  quit-asked save-step !  0 save-yes !  then  endof
        quit-asked of  yes-no
            confirm? if  save-yes @ if  se-decide  false kept  close-menu  else  ask-again  then  then
            back? if  ask-again  then  endof
        3 of  1 save-t +!  save-t @ 60 >=  confirm? or if  close-menu  then  endof
    endcase ;
: yes-no-view ( -- )  s" Yes" $D0 $F8 save-yes @ lit  s" No" $118 $F8 save-yes @ 0= lit ;
: clear-view ( -- )
    $3C $B8 $188 $68 card
    save-step @ case
        clear-asked of  s" Save the clear data?" $100 $CC $FFD890 lit-centred  yes-no-view  endof
        quit-asked of  s" Quit without saving?" $100 $CC $FFD890 lit-centred  yes-no-view  endof
        2 of  s" Saving..." $100 $E0 $FFD890 lit-centred  endof
        3 of  s" Saved." $100 $E0 $FFD890 lit-centred  endof
    endcase ;
