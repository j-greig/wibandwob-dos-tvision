app Where is Wob
about A map below, the place itself above. Walk on the one and Wib walks in the other. Light four lamps in the fog.
size 80
can desk
colours night
let lit = 0
let found = 0
let steps = 0
let moved = 0
calc wx = x(isle) - 33
calc wz = (8 - y(isle)) * 3
start : run open_land title="the place" x=0 y=0 w=80 h=30 text="length 9999|seed 3|sky west=300 clouds=.1|hour 22|sea 3|fog 15|grow island 0 0 34 y=5 high=1 rough=.3|grow hill 0 12 13 high=6 rough=.1|put pine 10 3|put tree -28 -6|put tree 12 15|put rock -22 0|put rock 26 6|put tree 5 12|put tree -19 12|put rock 10 -12|put tree -11 0|put tree 5 -15|put pine 28 -3|put rock -28 0|put pine -13 12|put tree -10 -12|put tree 16 0|put tree 25 -3|put pine 6 -3|put tree -5 -12|put tree 16 9|put pine -23 -12|put pine -24 6|put pine -6 9|put tree -10 9|put pine 11 9|put tree 17 15|put pine -27 6|being wib 0 -15|voice far colour=#FFDD00|captions bottom|lamp on=wib reach=7|say wib \"wob?\" at=1.5 over=2|camera follow=wib away=13 up=6 around=0"; run move_window id=self x=0 y=30; run focus_window id=self
colour black on {if(found, "bright green", if(lit == 4, "bright yellow", "cyan"))}
head {if(found, "FOUND. Wob was at the top the whole time.", if(lit == 4, "The fog has gone. Somebody is at the top.", "WHERE IS WOB  ·  the map  ·  light the lamps"))}
colour
map isle
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
~~~~~~~~~~~~~~~~~~.............................~~~~~~~~~~~~~~~~~~~
~~~~~~~~~~~~................................T....T...~~~~~~~~~~~~~
~~~~~~~~.....T.....P.................T...................~~~~~~~~~
~~~~~.................T...P................P....T...........~~~~~~
~~~~.P..P....l........................................l...R..~~~~~
~~~.......................................P...................~~~~
~~..R.....R..........T..........................T..............~~~
~~~...................................P..................T..P.~~~~
~~~~T...........l............................................~~~~~
~~~~~..............................................l........~~~~~~
~~~~~~~~.P............T....T..............R..............~~~~~~~~~
~~~~~~~~~~~~....................@....T...............~~~~~~~~~~~~~
~~~~~~~~~~~~~~~~~~.............................~~~~~~~~~~~~~~~~~~~
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
end
tile ~ bright blue on blue "~" solid
tile . dark grey on black "·"
tile T green on black "♣" solid
tile P green on black "♠" solid
tile R grey on black "▲" solid
tile @ black on bright magenta "☻"
tile l bright yellow on brown "o" take : lit = lit + 1; do lamp
tile L bright yellow on black "☼" solid
tile W black on bright yellow "☻" solid : do meet if found == 0
row 20 * 22
text Lamps {repeat("☼", lit)}{repeat("·", 4 - lit)}
text {if(found, "", if(lit == 4, "Go up.", if(lit == 0, "Arrows walk. The o is a lamp.", "The fog goes back a little.")))}
text {steps} steps
end
key right : walk right; do go
key left : walk left; do go
key up : walk up; do go
key down : walk down; do go
do go : steps = steps + 1; moved = 1
every 0.25 if moved : moved = 0; run land_line line="walk wib {wx} {wz} at=now over=.3"
do lamp : run land_line line="put lamp {wx + 2} {wz} at=now fall=9"; run land_line line="fog {item(far, lit)} at=now over=2"; after 0.9 do word; after 4 do dawn if lit == 4
list far = "21", "28", "36", "44"
list words = "wib \"wob? i found a lamp.\"", "wib \"it's bigger than you said it was.\"", "wib \"say something square.\"", "far \"Square.\""
do word : run land_line line="say {item(words, lit)} at=now over=2.6"
do dawn : run land_line line="being wob 0 12 at=now"; run land_line line="being scramble 5 12 at=now"; run land_line line="fog 120 at=now over=5"; run land_line line="hour 29.6 at=now over=9"; run land_line line="camera follow=wib away=24 up=9 around=0 at=now"; place isle "W" 33 4 if left(isle, "W"); make isle "W" 33 4 if left(isle, "W") == 0
do meet : found = 1; run land_line line="camera follow=wob away=9 up=2 around=14 at=now"; run land_line line="say wib \"you could SEE me?\" at=now over=2.2"; after 2.6 do m2; after 6.4 do m3; after 9 do m4
do m2 : run land_line line="say wob \"I saw four lamps come on in the wrong order. I knew it was you.\" at=now over=3.6"
do m3 : run land_line line="sit wib at=now"; run land_line line="sit wob at=now"
do m4 : run land_line line="say wib \"i was bringing them to you.\" at=now over=2.6"
