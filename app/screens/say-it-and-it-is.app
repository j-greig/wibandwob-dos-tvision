app Say it and it is
about Tell a story a line at a time. What you say is there, and the line itself goes through the sky.
size 80
can desk
colours amber
let words = ""
let s = ""
let told = 0
let ground = 0
let us = 0
let cat = 0
let list story
list inks = "#FFFF55", "#55FFFF", "#FF55FF", "#55FF55", "#FF5555", "#FFAA00"
calc high = 28.5 - (told - 1) % 6 * 1.6
start : focus words; run open_land title="what was said" x=0 y=0 w=80 h=33 text="length 9999|seed 11|drawn lines|sky west=10 clouds=0|hour 22|sea 1|captions bottom|camera 0 20 -44 look=0,12,4 drift=0"; run move_window id=self x=0 y=33; run focus_window id=self
head SAY IT AND IT IS  ·  {if(told, plural(told, "line") + " so far", "there is nothing yet")}
feed story 8
line
field words Then : do tell if words != ""
foot hill tree tower castle house lamp flower sea bird rain snow night morning we
do tell : told = told + 1; s = " " + lower(words) + " "; add story words; do sky; words = ""; do earth if ground == 0; after 0.4 do stand; after 0.8 do air; after 1.2 do folk
do sky : run land_line line="thread \"{pad(replace(words, "\"", "'"), 64)}\" -24 {high} 12 0 {high} 12 24 {high} 12 at=now over=3 apart={0.77 + max(0, (told - 1) % 6 - 3) * 0.015} colour={item(inks, (told - 1) % 6 + 1)}"
do earth : ground = 1; run land_line line="grow island 0 4 30 y=4 high=1 rough=0"; run land_line line="grow hill 0 10 19 high=9 rough=0"; run land_line line="arrive 0 6 at=now over=5 from=0 to=60"
do stand : do tree if has(s, "tree"); run land_line line="put tower 9 13 at=now fall=16" if has(s, "tower"); run land_line line="put castle 17 10 at=now over=2" if has(s, "castle"); run land_line line="put wibhouse -3 11 at=now fall=14" if has(s, "house"); run land_line line="put lamp 5 -4 at=now fall=10" if has(s, "lamp") or has(s, "light")
do tree : run land_line line="grow wood 0 4 27 many=14 piece=tree,pine clear=10 at=now over=3"
do air : run land_line line="grow wood 0 0 24 many=16 piece=flower,flower,bush clear=8 apart=2 at=now over=3" if has(s, "flower"); run land_line line="sea 3.2 at=now over=3" if has(s, "sea"); run land_line line="birds 0 22 8 many=7" if has(s, "bird"); run land_line line="weather rain at=now until=now+16" if has(s, "rain"); run land_line line="weather snow at=now until=now+30" if has(s, "snow"); run land_line line="hour {if(has(s, "morning"), 32, 22)} at=now over=5" if has(s, "morning") or has(s, "night"); do paint if has(s, "colour") or has(s, "color")
do paint : run land_line line="drawn faces at=now"; run land_line line="mode vga at=now"
do folk : do we if has(s, " we ") and us == 0; do puss if has(s, " cat") and cat == 0
do we : us = 1; run land_line line="being wib 3 -20 at=now"; run land_line line="being wob 6 -21 at=now"; run land_line line="walk wib 0 2 at=now over=8"; run land_line line="walk wob 4 1 at=now over=8.6"
do puss : cat = 1; run land_line line="being scramble -4 -18 at=now"; run land_line line="walk scramble -5 0 at=now over=6"
