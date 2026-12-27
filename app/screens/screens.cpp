// Written by app/screens/embed.py from the .app files beside it. Do not edit.
#include "../desk_app.h"

namespace deskapp {
const std::vector<std::pair<const char*, const char*>>& screens() {
    static const std::vector<std::pair<const char*, const char*>> all = {
    {"apology-machine",
     R"~~~(app Apology machine
about Apologies made out of parts
size 90
colours red on yellow
list whats = "the soup", "the noise", "your hat"
list whys = "a gull advised me", "I was a bit early", "the moon was loud"
list nexts = "I will knock", "I will use a bowl", "I will be a chair"
let a = "..."
let b = "..."
let c = "..."
head THE APOLOGY MACHINE  Mk III
row
box Sorry for
show whats 4 : a = chosen(whats)
end
box Because
show whys 4 : b = chosen(whys)
end
box Next time
show nexts 4 : c = chosen(nexts)
end
end
box Your apology
text I am sorry for {a},
text because {b}.
text Next time {c}.
end
button Send it : say "Accepted, barely"
foot ☼ all apologies final
)~~~"},
    {"bathroom-mirror",
     R"~~~(app Bathroom mirror
about Draw on it with a finger; s is the shower, w wipes it. What was written comes back with the steam
size 80 50
colours white on black
let steam = 0
let here = 1
let year = "2026"
map glass
.....gggg........gg..g.gg.ggggg....ggggg..ggg.........gggg.ggggg.ggggg........
.....gg..g..ggg..ggg.g.gg...gg.....gg....gg..g.gggg..gg....gg......gg.........
.....gg..g.gg..g.ggggg......gg.....gggg..gg..g.gg..g.gg....gggg....gg.........
.....gg..g.gg..g.gg.gg......gg.....gg....gg..g.gggg..gg.gg.gg......gg.........
.....gg..g.gg..g.gg..g......gg.....gg....gg..g.gggg..gg..g.gg......gg.........
.....gggg..gg..g.gg..g......gg.....gg.....ggg..gg.gg..gggg.ggggg...gg.........
............ggg................................gg..g..........................
..............................................................................
.....ggggg..gggg..gggg..gggg..................................................
.....gg....gg....gg....gg.....................................................
.....gggg..gg....gg.....ggg...................................................
.....gg....gg.gg.gg.gg....gg..................................................
.....gg....gg..g.gg..g....gg..................................................
.....ggggg..gggg..gggg.gggg...................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
..............................................................................
end
tile . black on black " "
tile g black on black " "
tile f white on light gray "░"
every 0.1 if steam : swap glass "." "f" 85
every 0.1 if not steam : swap glass "f" "." 110
touch : make glass "g" touchx touchy + 1; make glass "g" touchx + 1 touchy + 1
start : after 1.5 steam = 1
key s : steam = 1 - steam
key w : swap glass "g" "."
key l : here = 0; flip year = "2031"
colour light gray
at 1 33
text ╘════════════════════════════════════════════════════════════════════════════╛
colour dark gray
if not steam
at 58 3
art
        ╱╱
      ╱╱
    ╱╱    ╱
  ╱╱    ╱
╱╱    ╱
end
end
colour cyan
at 26 41
art
╭──────────┬──┬──────────╮
╰┐         ╰──╯         ┌╯
 ╰──────────┬┬──────────╯
            ││
            ││
            ││
            ││
end
colour yellow
at 28 36 22 3
big {year}
colour bright magenta
if here
at 5 37
art
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    ◡    │
└────┬────┘
     │
     │
     │
 ╱───┴───╲
 │       │
end
end
colour yellow
if here
at 63 37
art
╭─┐     ╭─┐
│○│     │◕│
│ └─────┘ │
│    ─    │
└────┬────┘
     │
     │
     │
 ╱───┴───╲
 │       │
end
end
colour brown
if here
at 18 42
art
┌──────┐
│BOOKS │
├──────┤
│PANS  │
└──────┘
end
end
)~~~"},
    {"bear-form",
     R"~~~(app Bear application
about An application form to be a bear
size 56
colours white on magenta
ground ░ bright magenta on magenta
let who = ""
let weight = ""
let fish = 0
let kind = "Brown"
head MINISTRY OF BEARS ~ Form B-1
gap
box Application to be a bear
colour black on yellow
field who Name
field weight Weight
colour
check fish I like fish
gap
text What sort of bear
choice kind "Brown", "Polar", "Other"
gap
button Apply : say "Bears have names" if who == ""; say "Welcome, {who}" if who != ""
end
gap
foot ʕ•ᴥ•ʔ  no honey past this point
)~~~"},
    {"boat-launcher",
     R"~~~(app Harbour launcher
about A program launcher for a boat club, 1991
size 72
colours white on blue
ground ░ green on bright green
list boats = "Kipper", "Old Susan", "Two Left Oars", "Dave"
head HARBOUR MENU
gap
row 24 *
colour yellow on blue
box Boats
show boats 4
end
colour white on blue
box About
text {chosen(boats)}
line
if chosen(boats) == "Kipper"
text smells the way you would hope
end
if chosen(boats) == "Old Susan"
text leaks on Tuesdays
end
if chosen(boats) == "Two Left Oars"
text goes round in circles, proudly
end
if chosen(boats) == "Dave"
text not a boat
end
end
end
gap
foot Arrows choose a vessel ~ Harbour Sailing Club 1991
)~~~"},
    {"bread-clock",
     R"~~~(app Bread clock
about A clock for bread
size 62
colours yellow on brown
let sour = 0
let rolls = 0
let bun = 0
every 0.1 : bun = min(20, bun + 1); rolls = min(60, rolls + 1); sour = min(150, sour + 1)
head THE BREAD CLOCK
gap
big {clock()}
gap
row 14 * 8
text Sourdough
meter sour of 150
text {if(sour >= 150, "out", "in")}
end
row 14 * 8
text Rolls
meter rolls of 60
text {if(rolls >= 60, "out", "in")}
end
row 14 * 8
text A Bun
meter bun of 20
text {if(bun >= 20, "out", "in")}
end
gap
button New batch : sour = 0; rolls = 0; bun = 0
foot Do not open the oven to look
)~~~"},
    {"budget-sheet",
     R"~~~(app budget-sheet
about Accounts for a small ghost train.
size 60
colours black on grey
let list costs = "Coal | 40", "Sheets | 12", "Screaming | 8"
let what = ""
let cost = ""
let ok = 0
colour white on red
head GHOSTCALC 2.0   ·   THE SMALL GHOST TRAIN
colour
gap
box RUNNING COSTS
table costs 10 Item, Pounds
line
text Total {money(sum(costs, 2))}
end
box NEW LINE
field what Item : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
field cost Pounds : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
button Put it in : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
end
colour white on red
foot Mind the tunnel. Enter or Put it in.
colour
)~~~"},
    {"castle-of-tuesdays",
     R"~~~(app castle-of-tuesdays
about A walk through three rooms of a castle.
size 62 18
colours white on blue
let cup = 0
let talk = 0
let reply = ""
head THE CASTLE OF TUESDAYS
map castle
##########################################################
#..................#..................#..................#
#..................#..................#..................#
#..................#..................#........*.........#
#..................#..................#..................#
#...@T.............D........K.........D..................#
#..................#..................#..................#
#..................#..................#..................#
#..................#..................#..................#
#..................#..................#..................#
##########################################################
end
tile # brown on black "▓" solid
tile . dark grey on black "·"
tile D bright yellow on black "░"
tile T bright cyan on black "♥" take : cup = 1; say "You pick up a teacup."
tile K bright magenta on black "☻" solid : talk = 1
tile * bright red on black "♣" solid : say "A very small throne."
tile @ yellow on black "☺"
sign castle 3 3 ENTRY HALL
sign castle 23 3 THE CLERK
sign castle 42 3 TUESDAY ROOM
text {if(cup, "You carry a teacup.", "Your hands are empty.")}
text {reply}
if talk
at centre 46
box The clerk
if cup
text "Is that MY teacup? Where did you find it?"
button By the door : reply = "Clerk: By the door! I have looked since Monday."; talk = 0
button It is mine now : reply = "Clerk: Then you must fill in form 7B. In tea."; talk = 0
else
text "It is Tuesday. Do you have an appointment?"
button Yes : reply = "Clerk: Impossible. I never make them."; talk = 0
button No : reply = "Clerk: Good. Come back on Tuesday."; talk = 0
end
end
end
foot Arrows walk. Walk into ☻ to talk.
)~~~"},
    {"cat-elevator",
     R"~~~(app cat-elevator
about Get the cat into the lift. The cat does not want to.
size 84
colours white on black
let fish = 0
let open = 0
let tries = 0
let won = 0
let caught = 0
let t = 0
let list diary = "You are @. The cat is C.", "Red button calls the lift.", "The cat flees you. It likes sardines more."
row 58 *
colour white on black
map lobby
######################################################
#.....................##LLLLLLL##....................#
#..p..............p...##LLLLLLL##...p.............p..#
#.....................##LLLLLLL##....................#
#.....................##LLLLLLL##....................#
#....ssssss..........B##DDDDDDD##....................#
#....ssssss.............................ddddddddd....#
#....................................................#
#....................................................#
#.............C......................................#
#....................................................#
#.............p......................................#
#......................................p.............#
#.......ttt.......................................p..#
#...................rrrrrrrrrrrrrr...................#
#...................rrrrrrrrrrrrrr...................#
#...................rrrrrrrrrrrrrr...................#
#....................................................#
#..........................@.........................#
#..p..............................................S..#
#....................................................#
######################################################
end
colour bright white on blue
box - CAT LIFT -
colour bright yellow on blue
text Lift doors: {if(open, "OPEN", "SHUT")}
text Sardine: {if(caught, "being eaten", if(fish, "in your pocket", "bottom right ≈"))}
text Attempts: {tries}
gap
colour bright white on blue
if won
colour black on bright green
art centre
                 
  ╔═════╦═════╗   
  ║  /\_║_/\  ║   
  ║ ( ò ║ ó ) ║   
  ║  > ^║^ <  ║   
  ╚═════╩═════╝   
                 
end
colour black on bright green
centre THE CAT IS GOING UP.
centre It wanted ground.
else
if caught
colour black on bright yellow
centre SHUT THE DOORS
centre sardine left: {t}
meter t of 15
else
art centre
  /\_/\  
 ( -.- ) 
  > ^ <  
end
centre {if(tries == 0, "Cat: no.", if(tries == 1, "Cat: still no.", "Cat: absolutely no."))}
end
end
colour bright white on blue
line
feed diary 6
gap
button Start over : restart
end
end
foot Arrows walk. Walk into things to use them.
tile # yellow on brown "▓" solid
tile . dark grey on black "·"
tile s bright white on magenta "▄" solid
tile d bright yellow on brown "═" solid
tile p bright green on black "♣" solid
tile r bright red on red "░" any : won = won
tile t black on cyan "╥" solid
tile @ bright white on blue "☻"
tile C bright yellow on black "C" flee 0.45
tile c bright yellow on brown "c" solid : do nudge
tile L dark grey on brown "░" any : do car if by == "C" or by == "k"
tile D white on dark grey "║" solid : add diary "The doors are shut. Red button."
tile B bright white on red "●" solid : do button
tile S bright cyan on black "≈" take : fish = 1; swap lobby "C" "k"; add diary "SARDINE. The cat now loves you. Walk into the lift."
tile k bright yellow on black "C" chase 0.55 : do ate
do button : do slam if caught and open; do toggle if not caught and not won
do toggle : open = 1 - open; swap lobby "D" "o" if open; swap lobby "o" "D" if not open; add diary if(open, "DING. Doors open.", "Doors shut. Nobody inside matters.")
tile o dark grey on brown " " any : won = won
do slam : open = 0; swap lobby "o" "D"; won = 1; caught = 0; ring; say "The doors close. The cat looks at you through the gap for the whole of the journey."
do car : do stay if fish and not caught and not won; do leave if not fish and not caught
do stay : caught = 1; fish = 0; t = 15; tries = tries + 1; swap lobby "k" "c"; add diary "The cat is eating in the lift. Slip past. Press the button. NOW."
do leave : tries = tries + 1; do out; add diary if(tries == 1, "It came in to prove it could leave. It left.", if(tries == 2, "It looked at the ceiling and left. No fish, no deal.", "It is not a lift cat. It is a sardine cat."))
do ate : fish = 0; swap lobby "k" "C"; do fresh; add diary "The cat caught you and ate the sardine right there. In the lobby."
do fresh : make lobby "S" 51 20
do out : place lobby "C" 10 12 if tries % 2 == 1; place lobby "C" 45 12 if tries % 2 == 0
do nudge : add diary "Do not nudge an eating cat."
every 1 if caught : t = t - 1; do bored if t <= 0
do bored : caught = 0; swap lobby "c" "C"; do out; do fresh; add diary "Sardine finished. Cat leaves. There is another one."
)~~~"},
    {"cat-map",
     R"~~~(app Cat map
about Where is the cat
size 62
colours green
list rooms = "Kitchen", "Hall", "Attic", "Bed"
list seen = "Kitchen"
let r = 1
let room = "Kitchen"
start : clear seen; add seen "Kitchen"
every 1 : r = (r - 1 + random(1, 3)) % 4 + 1; room = item(rooms, r); place house "C" 8 4 if r == 1; place house "C" 22 4 if r == 2; place house "C" 8 9 if r == 3; place house "C" 22 9 if r == 4; add seen room; limit seen 11
head WHERE IS THE CAT
row 32 *
box The house
map house
##############################
#.............#..............#
#............................#
#......C......#..............#
#.............#..............#
#######.##############.#######
#.............#..............#
#.............#..............#
#............................#
#.............#..............#
##############################
end
text The cat is in the {room}
end
box Log
show seen 11
end
end
tile # bright green on black "█"
tile . green on black
tile C bright yellow "C"
sign house 4 2 Kitchen
sign house 20 2 Hall
sign house 5 7 Attic
sign house 21 7 Bed
foot newest at the bottom
)~~~"},
    {"cellar-crawl",
     R"~~~(app cellar-crawl
about Three cellars, two rats, one hat.
colours grey on black
ground black
let health = 10
colour bright yellow
head THE CELLARS UNDER THE HATSHOP
colour bright red
text Health {health}
meter health of 15
colour
map cellar
####################################
#..........#...........#...........#
#..........#...........#.....r.....#
#...@P.................#...........#
#..........#...........#...........#
#..........#......................s#
#..........#...........#...........#
####################################
end
tile # brown on black "▓" solid
tile . dark grey on black "·"
tile @ bright yellow "☻"
tile P bright magenta "P" take : health = health + 5
tile r bright red "r" chase 0.6 : swap cellar "r" "." if by == "@"; health = health - 1 if by != "@"
tile s bright red "r" chase 0.8 : swap cellar "s" "." if by == "@"; health = health - 1 if by != "@"
foot arrows walk   bump a rat to squash it   P is good for you
when health <= 0 : say "The rats have your hat"; reset cellar; health = 10
)~~~"},
    {"chat-with-lift",
     R"~~~(app chat-with-lift
about A chat with a lift that would rather not.
size 72
colours grey on black
let msg = ""
let due = 0
let list said = "Lift: Oh. It's you."
let list queue
let list sulks = "Lift: I was having a lovely stand still.", "Lift: Up. Down. Nobody asks about sideways.", "Lift: Press what you like. You will anyway.", "Lift: I've had a long day of being a box.", "Lift: Mm. Is that my problem?", "Lift: The doors and I are not speaking."
colour yellow on blue
head ◆ lift  ·  session on floor 3½  ·  mood: heavy
colour
gap
feed said 16
line
colour bright white
field msg Say : add said "You: " + msg if msg != ""; add queue if(has(lower(msg), "stairs"), "Lift: Fine. Go.", pick(sulks)) if msg != ""; after 1.2 due = 1 if msg != ""; clear msg
colour dark grey
foot enter to send  ·  the lift may take its time
colour
when due == 1 : add said item(queue, 1) if count(queue) > 0; drop queue 1 if count(queue) > 0; due = 0
)~~~"},
    {"committee-of-one",
     R"~~~(app committee-of-one
about Six windows that disagree.
size 78 20
colours white on black
let a0 = 0
let w0 = "Not a penny."
let a1 = 0
let w1 = "No more ponds."
let a2 = 0
let w2 = "Biscuits are a trap."
let a3 = 0
let w3 = "Rain. Disagree."
let a4 = 0
let w4 = "Orange? Never."
let a5 = 0
let w5 = "I object to all."
head THE COMMITTEE OF ONE
row
colour yellow on red
box Treasury
text {w0}
gap
button Spend : do p0
end
colour black on bright green
box Parks
text {w1}
gap
button Plant : do p1
end
colour white on magenta
box Snacks
text {w2}
gap
button Chew : do p2
end
colour
end
row
colour black on bright cyan
box Weather
text {w3}
gap
button Forecast : do p3
end
colour bright yellow on blue
box Rhymes
text {w4}
gap
button Rhyme : do p4
end
colour black on yellow
box Objections
text {w5}
gap
button Object : do p5
end
colour
end
foot {a0+a1+a2+a3+a4+a5} of 6 agree
do p0 : w1 = if(a1, "No again.", "Ponds are lovely."); a1 = 1 - a1; w2 = if(a2, "Biscuits are a trap.", "Biscuits for all."); a2 = 1 - a2
do p1 : w2 = if(a2, "No again.", "Biscuits for all."); a2 = 1 - a2; w3 = if(a3, "Rain. Disagree.", "Sunny with consent."); a3 = 1 - a3
do p2 : w3 = if(a3, "No again.", "Sunny with consent."); a3 = 1 - a3; w4 = if(a4, "Orange? Never.", "Door hinge. Yes."); a4 = 1 - a4
do p3 : w4 = if(a4, "No again.", "Door hinge. Yes."); a4 = 1 - a4; w5 = if(a5, "I object to all.", "Objection withdrawn."); a5 = 1 - a5
do p4 : w5 = if(a5, "No again.", "Objection withdrawn."); a5 = 1 - a5; w0 = if(a0, "Not a penny.", "Fine, a penny."); a0 = 1 - a0
do p5 : w0 = if(a0, "No again.", "Fine, a penny."); a0 = 1 - a0; w1 = if(a1, "No more ponds.", "Ponds are lovely."); a1 = 1 - a1
)~~~"},
    {"department-of-doors",
     R"~~~(app Department of Doors
about Twelve doors and what is behind them
size 72
colours white on black
head THE DEPARTMENT OF DOORS
row
colour white on red
box 1
gap
button Door 1 : say "a mop, standing to attention"
gap
end
colour black on yellow
box 2
gap
button Door 2 : say "the sea, folded"
gap
end
colour white on magenta
box 3
gap
button Door 3 : say "you, earlier"
gap
end
colour black on green
box 4
gap
button Door 4 : say "forty identical hats"
gap
end
end
row
colour black on cyan
box 5
gap
button Door 5 : say "a queue for another door"
gap
end
colour white on blue
box 6
gap
button Door 6 : say "Tuesday"
gap
end
colour white on red
box 7
gap
button Door 7 : say "a smaller department"
gap
end
colour black on yellow
box 8
gap
button Door 8 : say "the noise the fridge makes"
gap
end
end
row
colour black on green
box 9
gap
button Door 9 : say "a horse on its break"
gap
end
colour white on magenta
box 10
gap
button Door 10 : say "all the other handles"
gap
end
colour white on blue
box 11
gap
button Door 11 : say "a wall, very convincing"
gap
end
colour black on cyan
box 12
gap
button Door 12 : say "the manager, asleep"
gap
end
end
foot Please close each door behind your eyes
)~~~"},
    {"election-of-chairs",
     R"~~~(app election-of-chairs
about Live election night for chairs.
size 70
colours bright yellow on blue
let stool = 0
let pew = 0
let recliner = 0
let beanbag = 0
let winner = ""
let n = 1
let slide = 60
let list news = "Ottoman refuses to concede it is not a chair", "Turnout high among dining sets", "Deckchair folds under questioning", "Exit poll: everyone sat down", "Throne says it is above all this"
colour bright white on red
head ★ CHAIR DECISION NIGHT ★ LIVE ★ FIRST TO 100 ★
colour
gap
colour bright yellow on red
box STOOL  {stool}
meter stool of 100
end
colour bright white on blue
box PEW  {pew}
meter pew of 100
end
colour blue on yellow
box RECLINER  {recliner}
meter recliner of 100
end
colour bright white on red
box BEANBAG  {beanbag}
meter beanbag of 100
end
colour black on bright yellow
foot NEWS ► {pad(item(news, n), -slide)}
colour
if winner != ""
at centre 56
colour bright yellow on red
box DECLARATION
big WINNER
big {upper(winner)}
centre WINNER {winner}
end
colour
end
every 0.7 if winner == "" : stool = min(100, stool + random(1, 6)) if winner == ""; winner = "Stool" if stool == 100 and winner == ""; pew = min(100, pew + random(1, 6)) if winner == ""; winner = "Pew" if pew == 100 and winner == ""; recliner = min(100, recliner + random(1, 6)) if winner == ""; winner = "Recliner" if recliner == 100 and winner == ""; beanbag = min(100, beanbag + random(1, 6)) if winner == ""; winner = "Beanbag" if beanbag == 100 and winner == ""
every 0.15 : slide = slide - 1; n = n % count(news) + 1 if slide < len(item(news, n)); slide = 60 if slide < len(item(news, n))
)~~~"},
    {"fireflies",
     R"~~~(app Fireflies
about A field at night, a porch light, and a torch. Put them out and wait. The far house has a light too
size 80 50
colours white on black
let lamp = 1
let torch = 0
let far = 1
let alone = 1
let c = 0
let g = 0
let e = 0
let glow = 0
let beat = 0
let p1 = 0.89
let w1 = 0.0508
let f1 = 0
let p2 = 0.50
let w2 = 0.0488
let f2 = 0
let p3 = 0.25
let w3 = 0.0494
let f3 = 0
let p4 = 0.21
let w4 = 0.0493
let f4 = 0
let p5 = 0.87
let w5 = 0.0491
let f5 = 0
let p6 = 0.05
let w6 = 0.0511
let f6 = 0
let p7 = 0.57
let w7 = 0.0512
let f7 = 0
let p8 = 0.40
let w8 = 0.0510
let f8 = 0
let p9 = 0.65
let w9 = 0.0507
let f9 = 0
let p10 = 0.74
let w10 = 0.0500
let f10 = 0
let p11 = 0.09
let w11 = 0.0493
let f11 = 0
let p12 = 0.87
let w12 = 0.0510
let f12 = 0
let p13 = 0.92
let w13 = 0.0496
let f13 = 0
let p14 = 0.66
let w14 = 0.0507
let f14 = 0
let p15 = 0.64
let w15 = 0.0508
let f15 = 0
let p16 = 0.53
let w16 = 0.0504
let f16 = 0
let p17 = 0.69
let w17 = 0.0494
let f17 = 0
let p18 = 0.92
let w18 = 0.0511
let f18 = 0
let p19 = 0.07
let w19 = 0.0512
let f19 = 0
let p20 = 0.96
let w20 = 0.0504
let f20 = 0
let p21 = 0.04
let w21 = 0.0510
let f21 = 0
let p22 = 0.13
let w22 = 0.0512
let f22 = 0
let p23 = 0.67
let w23 = 0.0489
let f23 = 0
let p24 = 0.17
let w24 = 0.0503
let f24 = 0
let p25 = 0.57
let w25 = 0.0506
let f25 = 0
let p26 = 0.93
let w26 = 0.0493
let f26 = 0
let p27 = 0.00
let w27 = 0.0511
let f27 = 0
let p28 = 0.01
let w28 = 0.0509
let f28 = 0
let p29 = 0.12
let w29 = 0.0508
let f29 = 0
let p30 = 0.78
let w30 = 0.0509
let f30 = 0
let p31 = 0.55
let w31 = 0.0509
let f31 = 0
let p32 = 0.20
let w32 = 0.0504
let f32 = 0
let p33 = 0.33
let w33 = 0.0510
let f33 = 0
let p34 = 0.77
let w34 = 0.0499
let f34 = 0
let p35 = 0.53
let w35 = 0.0488
let f35 = 0
let p36 = 0.03
let w36 = 0.0502
let f36 = 0
let p37 = 0.49
let w37 = 0.0509
let f37 = 0
let p38 = 0.61
let w38 = 0.0491
let f38 = 0
let p39 = 0.36
let w39 = 0.0507
let f39 = 0
let p40 = 0.52
let w40 = 0.0488
let f40 = 0
let p41 = 0.84
let w41 = 0.0508
let f41 = 0
let p42 = 0.09
let w42 = 0.0501
let f42 = 0
let p43 = 0.38
let w43 = 0.0507
let f43 = 0
colour blue on black
at 0 0
art
 
                                              '              '
                                                           .     .     .
                                       .                 '
                                .        ''
                                            '    '          '
           '                                .     .              '.
end
colour {if(far, "dark grey", if(g > 3, "green", "dark grey"))}
at 0 6
art
 
 
                                                                    ░░
                                                           ░░░░░░░░░░░░░░
                                                         ░░░░░░░░░░░░░░░░░░░░░
                                                   ░░░░░░░░░░░░░░░░░░░░░░░░░░░
                                                 ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░
░    ░░░░     ░░░░     ░░░░     ░░░░░   ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░
end
colour dark grey on black
at 63 4
art
 ╱▔▔▔╲ 
╱_____╲
│     │
end
colour {if(far, "black on yellow", "dark grey on black")}
at 65 6
art
▪ ▪
end
colour {if(c > 14 or glow, "bright green", if(lamp, "green", "dark grey"))}
at 0 13
art
     .            '                   .             ,,   .           .  . ,   
'.         ,    '   '         ,,      ' '   ,  .                              
   '                  '    '   '                                ,         ,   
 , '  .         ,                    '                        '               
  '          '     '   '   .        ,         ' .     '        ,   , .  '     
           ' '        .''  '          ,   ,     . '   . .    '            '   
     ,  '             '          ,   '           ,'  , ,  .     .          ,  
,     ,            ' '   '   '       '      '            . ''  '           '  
       ,   '              .    .     '' '                                     
                        '   ..     '''        '               '       '  ''   
   '     .        '      .    '.'   .'          ,           ,        ,       '
       ,    ,           ,        '    '    '    ,,          ,          ,  '   
.                                                   ,,' .    '.  .            
   '  '         ..,           .        .      ,       ,                       
 ' .          ''  '        ,,              ,           ,              ,      '
              '     '     ',  '',,    ,  ,       ''          .     ,       '  
               '        '..         ''   ',, ,'        '   . ,    .   ,      '
       ,        .      '               .  '  '  .    ,         , '      .     
        .      '      ,    '       ,          ,         '  '      ' ,   '  '' 
  '       ' ,       '          '  . '    ,   ' '    '     ''    '     '      '
     '                 , ,    ', '  .     ' ,    ..,      '               .   
     ',                         '                     .   ,.   '.  '  '  '    
      '    '     ,   '   '. . , .'',    ,,       ,'                '  ,       
end
colour {if(c > 14 or glow, "bright green", "green")}
at 0 35
art
     ,  ' '    ,,  ''',   '  ''',' ,   , ,      ,'     '  ,    ,      ' ',', '
     \' , ,| \,\,'\ \,|'|   ,'| || , |,||  | |,|' ,  | '       \\ ,\' |' ,|', 
 || |/|\|\,  \, , ,\||\| |||| , ,, | ||||\    |/|/||\,\|,\,|  /||  |\ \,/| \, 
\|||||||||\''\||\||'|\/|'\|//'||||\|||'||||||//||\|/|\|/\'|'|\/|||\|||\/'/|\||
|////|/|||//|||/||||/|\||/////||\||\||/||||||||||\|/|//\\/|\|/\\||/\|/\||||/|\
end
if lamp
colour black on yellow
at 1 8
art
  ▁▁▁▁▁  
 ╱     ╲ 
╱_______╲
end
colour yellow
at 0 11
art
   :  :  :
  :  :  :  :
 :  :  :  :  :
:  :   :  :   :
  :  :   :  :  :
 :   :  :   :   :
:  :   :   :  :  :
  :   :  :   :  :
:   :   :  :   :  :
  :   :   :   :  :
:   :   :  :   :  :
  :   :   :   :  :
:   :   :  :   :  :
end
end
if lamp == 0
colour dark grey on black
at 1 8
art
  ▁▁▁▁▁  
 ╱     ╲ 
╱_______╲
end
end
colour dark grey on black
at 5 0
art
│
│
│
│
│
│
│
│
end
if torch
colour black on bright green
at 30 14
art
  , '.' , .  .
end
at 26 15
art
' .  ,''.,,'  .,    ..
end
at 24 16
art
              .   ' ,''    .
end
at 23 17
art
 ,  '  ,     ..   .     ,', .  .
end
at 22 18
art
'      .        '  .   .,        .
end
at 22 19
art
.    ' .'    '  ',  . ''  '. ..  .
end
at 23 20
art
        . ,    ' , ,     ' . ,..
end
at 25 21
art
,  '     , '      ,.  .    .
end
at 29 22
art
   '..'    '  '    .
end
colour yellow
at 27 23
art
 : : : : : : : : : : :
end
at 27 24
art
: : : : : : : : : : :
end
at 27 25
art
 : : : : : : : : : :
end
at 27 26
art
: : : : : : : : : :
end
at 27 27
art
 : : : : : : : : :
end
at 28 28
art
: : : : : : : : :
end
at 28 29
art
 : : : : : : : :
end
at 28 30
art
: : : : : : : 
end
at 28 31
art
 : : : : : : 
end
at 28 32
art
: : : : : : 
end
at 29 33
art
 : : : : : 
end
at 29 34
art
: : : : : 
end
at 29 35
art
 : : : : 
end
at 29 36
art
: : : : 
end
at 29 37
art
 : : :
end
at 30 38
art
: : :
end
at 30 39
art
 : :
end
end
if f1
colour {if(f1 > 2, "yellow on black", "brown on black")}
at 27 21
text {if(f1 > 2, "░█░", " ▒ ")}
end
if f2
colour {if(f2 > 2, "yellow on black", "brown on black")}
at 18 24
text {if(f2 > 2, "░█░", " ▒ ")}
end
if f3
colour {if(f3 > 2, "yellow on black", "brown on black")}
at 42 16
text {if(f3 > 2, "░█░", " ▒ ")}
end
if f4
colour {if(f4 > 2, "yellow on black", "brown on black")}
at 17 14
text {if(f4 > 2, "░█░", " ▒ ")}
end
if f5
colour {if(f5 > 2, "yellow on black", "brown on black")}
at 13 24
text {if(f5 > 2, "░█░", " ▒ ")}
end
if f6
colour {if(f6 > 2, "yellow on black", "brown on black")}
at 47 21
text {if(f6 > 2, "░█░", " ▒ ")}
end
if f7
colour {if(f7 > 2, "yellow on black", "brown on black")}
at 26 28
text {if(f7 > 2, "░█░", " ▒ ")}
end
if f8
colour {if(f8 > 2, "yellow on black", "brown on black")}
at 29 17
text {if(f8 > 2, "░█░", " ▒ ")}
end
if f9
colour {if(f9 > 2, "yellow on black", "brown on black")}
at 65 )~~~"
     R"~~~(32
text {if(f9 > 2, "░█░", " ▒ ")}
end
if f10
colour {if(f10 > 2, "yellow on black", "brown on black")}
at 63 20
text {if(f10 > 2, "░█░", " ▒ ")}
end
if f11
colour {if(f11 > 2, "yellow on black", "brown on black")}
at 24 17
text {if(f11 > 2, "░█░", " ▒ ")}
end
if f12
colour {if(f12 > 2, "yellow on black", "brown on black")}
at 52 23
text {if(f12 > 2, "░█░", " ▒ ")}
end
if f13
colour {if(f13 > 2, "yellow on black", "brown on black")}
at 17 31
text {if(f13 > 2, "░█░", " ▒ ")}
end
if f14
colour {if(f14 > 2, "yellow on black", "brown on black")}
at 33 33
text {if(f14 > 2, "░█░", " ▒ ")}
end
if f15
colour {if(f15 > 2, "yellow on black", "brown on black")}
at 36 28
text {if(f15 > 2, "░█░", " ▒ ")}
end
if f16
colour {if(f16 > 2, "yellow on black", "brown on black")}
at 29 14
text {if(f16 > 2, "░█░", " ▒ ")}
end
if f17
colour {if(f17 > 2, "yellow on black", "brown on black")}
at 72 29
text {if(f17 > 2, "░█░", " ▒ ")}
end
if f18
colour {if(f18 > 2, "yellow on black", "brown on black")}
at 12 21
text {if(f18 > 2, "░█░", " ▒ ")}
end
if f19
colour {if(f19 > 2, "yellow on black", "brown on black")}
at 66 28
text {if(f19 > 2, "░█░", " ▒ ")}
end
if f20
colour {if(f20 > 2, "yellow on black", "brown on black")}
at 24 25
text {if(f20 > 2, "░█░", " ▒ ")}
end
if f21
colour {if(f21 > 2, "yellow on black", "brown on black")}
at 39 31
text {if(f21 > 2, "░█░", " ▒ ")}
end
if f22
colour {if(f22 > 2, "yellow on black", "brown on black")}
at 30 25
text {if(f22 > 2, "░█░", " ▒ ")}
end
if f23
colour {if(f23 > 2, "yellow on black", "brown on black")}
at 46 32
text {if(f23 > 2, "░█░", " ▒ ")}
end
if f24
colour {if(f24 > 2, "yellow on black", "brown on black")}
at 42 22
text {if(f24 > 2, "░█░", " ▒ ")}
end
if f25
colour {if(f25 > 2, "yellow on black", "brown on black")}
at 24 14
text {if(f25 > 2, "░█░", " ▒ ")}
end
if f26
colour {if(f26 > 2, "yellow on black", "brown on black")}
at 52 32
text {if(f26 > 2, "░█░", " ▒ ")}
end
if f27
colour {if(f27 > 2, "yellow on black", "brown on black")}
at 47 18
text {if(f27 > 2, "░█░", " ▒ ")}
end
if f28
colour {if(f28 > 2, "yellow on black", "brown on black")}
at 69 22
text {if(f28 > 2, "░█░", " ▒ ")}
end
if f29
colour {if(f29 > 2, "yellow on black", "brown on black")}
at 34 14
text {if(f29 > 2, "░█░", " ▒ ")}
end
if f30
colour {if(f30 > 2, "yellow on black", "brown on black")}
at 59 33
text {if(f30 > 2, "░█░", " ▒ ")}
end
if f31
colour {if(f31 > 2, "yellow on black", "brown on black")}
at 62 23
text {if(f31 > 2, "░█░", " ▒ ")}
end
if f32
colour {if(f32 > 2, "yellow on black", "brown on black")}
at 50 13
text {if(f32 > 2, "░█░", " ▒ ")}
end
if f33
colour {if(f33 > 2, "yellow on black", "brown on black")}
at 46 27
text {if(f33 > 2, "░█░", " ▒ ")}
end
if f34
colour {if(f34 > 2, "yellow on black", "brown on black")}
at 19 28
text {if(f34 > 2, "░█░", " ▒ ")}
end
if f35
colour {if(f35 > 2, "yellow on black", "brown on black")}
at 53 18
text {if(f35 > 2, "░█░", " ▒ ")}
end
if f36
colour {if(f36 > 2, "yellow on black", "brown on black")}
at 27 32
text {if(f36 > 2, "░█░", " ▒ ")}
end
if f37
colour {if(f37 > 2, "yellow on black", "brown on black")}
at 57 9
text {if(f37 > 2, "░█░", " ▒ ")}
end
if f38
colour {if(f38 > 2, "yellow on black", "brown on black")}
at 62 8
text {if(f38 > 2, "░█░", " ▒ ")}
end
if f39
colour {if(f39 > 2, "yellow on black", "brown on black")}
at 66 10
text {if(f39 > 2, "░█░", " ▒ ")}
end
if f40
colour {if(f40 > 2, "yellow on black", "brown on black")}
at 71 8
text {if(f40 > 2, "░█░", " ▒ ")}
end
if f41
colour {if(f41 > 2, "yellow on black", "brown on black")}
at 74 10
text {if(f41 > 2, "░█░", " ▒ ")}
end
if f42
colour {if(f42 > 2, "yellow on black", "brown on black")}
at 69 12
text {if(f42 > 2, "░█░", " ▒ ")}
end
if f43
colour {if(f43 > 2, "yellow on black", "brown on black")}
at 61 11
text {if(f43 > 2, "░█░", " ▒ ")}
end
if e == 0
colour black on bright magenta
at 17 40
art
╭───╮         ╭───╮
│   │         │   │
│   ╰─────────╯   │
│                 │
│                 │
│                 │
╰────────┬────────╯
╭────────┴────────╮
end
end
if e
colour black on bright magenta
at 17 40
art
╭───╮         ╭───╮
│ ◕ │         │ ○ │
│   ╰─────────╯   │
│                 │
│        ◡        │
│                 │
╰────────┬────────╯
╭────────┴────────╮
end
end
if e == 0
colour black on yellow
at 42 40
art
╭───╮         ╭───╮
│   │         │   │
│   ╰─────────╯   │
│                 │
│                 │
│                 │
╰────────┬────────╯
╭────────┴────────╮
end
end
if e
colour black on yellow
at 42 40
art
╭───╮         ╭───╮
│ ○ │         │ ◕ │
│   ╰─────────╯   │
│                 │
│        ◡        │
│                 │
╰────────┬────────╯
╭────────┴────────╮
end
end
if alone
colour black on white
at 64 41
button {if(lamp, "Porch out", "Porch on")} : lamp = 1 - lamp; do scatter if lamp
at 64 44
button {if(torch, "Torch out", "Torch on")} : torch = 1 - torch; do scatter if torch
end
key space : lamp = 1 - lamp; do scatter if lamp
touch : do scatter if touchy > 12 and touchy < 36; far = 1 - far if touchx > 60 and touchy < 9
do scatter : p1 = random(0, 100) / 100; p2 = random(0, 100) / 100; p3 = random(0, 100) / 100; p4 = random(0, 100) / 100; p5 = random(0, 100) / 100; p6 = random(0, 100) / 100; p7 = random(0, 100) / 100; p8 = random(0, 100) / 100; p9 = random(0, 100) / 100; p10 = random(0, 100) / 100; p11 = random(0, 100) / 100; p12 = random(0, 100) / 100; p13 = random(0, 100) / 100; p14 = random(0, 100) / 100; p15 = random(0, 100) / 100; p16 = random(0, 100) / 100; p17 = random(0, 100) / 100; p18 = random(0, 100) / 100; p19 = random(0, 100) / 100; p20 = random(0, 100) / 100; p21 = random(0, 100) / 100; p22 = random(0, 100) / 100; p23 = random(0, 100) / 100; p24 = random(0, 100) / 100; p25 = random(0, 100) / 100; p26 = random(0, 100) / 100; p27 = random(0, 100) / 100; p28 = random(0, 100) / 100; p29 = random(0, 100) / 100; p30 = random(0, 100) / 100; p31 = random(0, 100) / 100; p32 = random(0, 100) / 100; p33 = random(0, 100) / 100; p34 = random(0, 100) / 100; p35 = random(0, 100) / 100; p36 = random(0, 100) / 100
do scatterfar : p37 = random(0, 100) / 100; p38 = random(0, 100) / 100; p39 = random(0, 100) / 100; p40 = random(0, 100) / 100; p41 = random(0, 100) / 100; p42 = random(0, 100) / 100; p43 = random(0, 100) / 100
every 0.08 if lamp == 0 and torch == 0 : f1 = max(0, f1 - 1); p1 = p1 + w1 + if(p1 > 0.12, c * 0.018 * p1, 0); g = g + (p1 >= 1); f1 = 4 if p1 >= 1; p1 = 0 if p1 >= 1
every 0.08 if lamp == 0 and torch == 0 : f2 = max(0, f2 - 1); p2 = p2 + w2 + if(p2 > 0.12, c * 0.018 * p2, 0); g = g + (p2 >= 1); f2 = 4 if p2 >= 1; p2 = 0 if p2 >= 1
every 0.08 if lamp == 0 and torch == 0 : f3 = max(0, f3 - 1); p3 = p3 + w3 + if(p3 > 0.12, c * 0.018 * p3, 0); g = g + (p3 >= 1); f3 = 4 if p3 >= 1; p3 = 0 if p3 >= 1
every 0.08 if lamp == 0 and torch == 0 : f4 = max(0, f4 - 1); p4 = p4 + w4 + if(p4 > 0.12, c * 0.018 * p4, 0); g = g + (p4 >= 1); f4 = 4 if p4 >= 1; p4 = 0 if p4 >= 1
every 0.08 if lamp == 0 and torch == 0 : f5 = max(0, f5 - 1); p5 = p5 + w5 + if(p5 > 0.12, c * 0.018 * p5, 0); g = g + (p5 >= 1); f5 = 4 if p5 >= 1; p5 = 0 if p5 >= 1
every 0.08 if lamp == 0 and torch == 0 : f6 = max(0, f6 - 1); p6 = p6 + w6 + if(p6 > 0.12, c * 0.018 * p6, 0); g = g + (p6 >= 1); f6 = 4 if p6 >= 1; p6 = 0 if p6 >= 1
every 0.08 if lamp == 0 and torch == 0 : f7 = max(0, f7 - 1); p7 = p7 + w7 + if(p7 > 0.12, c * 0.018 * p7, 0); g = g + (p7 >= 1); f7 = 4 if p7 >= 1; p7 = 0 if p7 >= 1
every 0.08 if lamp == 0 and torch == 0 : f8 = max(0, f8 - 1); p8 = p8 + w8 + if(p8 > 0.12, c * 0.018 * p8, 0); g = g + (p8 >= 1); f8 = 4 if p8 >= 1; p8 = 0 if p8 >= 1
every 0.08 if lamp == 0 and torch == 0 : f9 = max(0, f9 - 1); p9 = p9 + w9 + if(p9 > 0.12, c * 0.018 * p9, 0); g = g + (p9 >= 1); f9 = 4 if p9 >= 1; p9 = 0 if p9 >= 1
every 0.08 if lamp == 0 and torch == 0 : f10 = max(0, f10 - 1); p10 = p10 + w10 + if(p10 > 0.12, c * 0.018 * p10, 0); g = g + (p10 >= 1); f10 = 4 if p10 >= 1; p10 = 0 if p10 >= 1
every 0.08 if lamp == 0 and torch == 0 : f11 = max(0, f11 - 1))~~~"
     R"~~~(; p11 = p11 + w11 + if(p11 > 0.12, c * 0.018 * p11, 0); g = g + (p11 >= 1); f11 = 4 if p11 >= 1; p11 = 0 if p11 >= 1
every 0.08 if lamp == 0 and torch == 0 : f12 = max(0, f12 - 1); p12 = p12 + w12 + if(p12 > 0.12, c * 0.018 * p12, 0); g = g + (p12 >= 1); f12 = 4 if p12 >= 1; p12 = 0 if p12 >= 1
every 0.08 if lamp == 0 and torch == 0 : f13 = max(0, f13 - 1); p13 = p13 + w13 + if(p13 > 0.12, c * 0.018 * p13, 0); g = g + (p13 >= 1); f13 = 4 if p13 >= 1; p13 = 0 if p13 >= 1
every 0.08 if lamp == 0 and torch == 0 : f14 = max(0, f14 - 1); p14 = p14 + w14 + if(p14 > 0.12, c * 0.018 * p14, 0); g = g + (p14 >= 1); f14 = 4 if p14 >= 1; p14 = 0 if p14 >= 1
every 0.08 if lamp == 0 and torch == 0 : f15 = max(0, f15 - 1); p15 = p15 + w15 + if(p15 > 0.12, c * 0.018 * p15, 0); g = g + (p15 >= 1); f15 = 4 if p15 >= 1; p15 = 0 if p15 >= 1
every 0.08 if lamp == 0 and torch == 0 : f16 = max(0, f16 - 1); p16 = p16 + w16 + if(p16 > 0.12, c * 0.018 * p16, 0); g = g + (p16 >= 1); f16 = 4 if p16 >= 1; p16 = 0 if p16 >= 1
every 0.08 if lamp == 0 and torch == 0 : f17 = max(0, f17 - 1); p17 = p17 + w17 + if(p17 > 0.12, c * 0.018 * p17, 0); g = g + (p17 >= 1); f17 = 4 if p17 >= 1; p17 = 0 if p17 >= 1
every 0.08 if lamp == 0 and torch == 0 : f18 = max(0, f18 - 1); p18 = p18 + w18 + if(p18 > 0.12, c * 0.018 * p18, 0); g = g + (p18 >= 1); f18 = 4 if p18 >= 1; p18 = 0 if p18 >= 1
every 0.08 if lamp == 0 and torch == 0 : f19 = max(0, f19 - 1); p19 = p19 + w19 + if(p19 > 0.12, c * 0.018 * p19, 0); g = g + (p19 >= 1); f19 = 4 if p19 >= 1; p19 = 0 if p19 >= 1
every 0.08 if lamp == 0 and torch == 0 : f20 = max(0, f20 - 1); p20 = p20 + w20 + if(p20 > 0.12, c * 0.018 * p20, 0); g = g + (p20 >= 1); f20 = 4 if p20 >= 1; p20 = 0 if p20 >= 1
every 0.08 if lamp == 0 and torch == 0 : f21 = max(0, f21 - 1); p21 = p21 + w21 + if(p21 > 0.12, c * 0.018 * p21, 0); g = g + (p21 >= 1); f21 = 4 if p21 >= 1; p21 = 0 if p21 >= 1
every 0.08 if lamp == 0 and torch == 0 : f22 = max(0, f22 - 1); p22 = p22 + w22 + if(p22 > 0.12, c * 0.018 * p22, 0); g = g + (p22 >= 1); f22 = 4 if p22 >= 1; p22 = 0 if p22 >= 1
every 0.08 if lamp == 0 and torch == 0 : f23 = max(0, f23 - 1); p23 = p23 + w23 + if(p23 > 0.12, c * 0.018 * p23, 0); g = g + (p23 >= 1); f23 = 4 if p23 >= 1; p23 = 0 if p23 >= 1
every 0.08 if lamp == 0 and torch == 0 : f24 = max(0, f24 - 1); p24 = p24 + w24 + if(p24 > 0.12, c * 0.018 * p24, 0); g = g + (p24 >= 1); f24 = 4 if p24 >= 1; p24 = 0 if p24 >= 1
every 0.08 if lamp == 0 and torch == 0 : f25 = max(0, f25 - 1); p25 = p25 + w25 + if(p25 > 0.12, c * 0.018 * p25, 0); g = g + (p25 >= 1); f25 = 4 if p25 >= 1; p25 = 0 if p25 >= 1
every 0.08 if lamp == 0 and torch == 0 : f26 = max(0, f26 - 1); p26 = p26 + w26 + if(p26 > 0.12, c * 0.018 * p26, 0); g = g + (p26 >= 1); f26 = 4 if p26 >= 1; p26 = 0 if p26 >= 1
every 0.08 if lamp == 0 and torch == 0 : f27 = max(0, f27 - 1); p27 = p27 + w27 + if(p27 > 0.12, c * 0.018 * p27, 0); g = g + (p27 >= 1); f27 = 4 if p27 >= 1; p27 = 0 if p27 >= 1
every 0.08 if lamp == 0 and torch == 0 : f28 = max(0, f28 - 1); p28 = p28 + w28 + if(p28 > 0.12, c * 0.018 * p28, 0); g = g + (p28 >= 1); f28 = 4 if p28 >= 1; p28 = 0 if p28 >= 1
every 0.08 if lamp == 0 and torch == 0 : f29 = max(0, f29 - 1); p29 = p29 + w29 + if(p29 > 0.12, c * 0.018 * p29, 0); g = g + (p29 >= 1); f29 = 4 if p29 >= 1; p29 = 0 if p29 >= 1
every 0.08 if lamp == 0 and torch == 0 : f30 = max(0, f30 - 1); p30 = p30 + w30 + if(p30 > 0.12, c * 0.018 * p30, 0); g = g + (p30 >= 1); f30 = 4 if p30 >= 1; p30 = 0 if p30 >= 1
every 0.08 if lamp == 0 and torch == 0 : f31 = max(0, f31 - 1); p31 = p31 + w31 + if(p31 > 0.12, c * 0.018 * p31, 0); g = g + (p31 >= 1); f31 = 4 if p31 >= 1; p31 = 0 if p31 >= 1
every 0.08 if lamp == 0 and torch == 0 : f32 = max(0, f32 - 1); p32 = p32 + w32 + if(p32 > 0.12, c * 0.018 * p32, 0); g = g + (p32 >= 1); f32 = 4 if p32 >= 1; p32 = 0 if p32 >= 1
every 0.08 if lamp == 0 and torch == 0 : f33 = max(0, f33 - 1); p33 = p33 + w33 + if(p33 > 0.12, c * 0.018 * p33, 0); g = g + (p33 >= 1); f33 = 4 if p33 >= 1; p33 = 0 if p33 >= 1
every 0.08 if lamp == 0 and torch == 0 : f34 = max(0, f34 - 1); p34 = p34 + w34 + if(p34 > 0.12, c * 0.018 * p34, 0); g = g + (p34 >= 1); f34 = 4 if p34 >= 1; p34 = 0 if p34 >= 1
every 0.08 if lamp == 0 and torch == 0 : f35 = max(0, f35 - 1); p35 = p35 + w35 + if(p35 > 0.12, c * 0.018 * p35, 0); g = g + (p35 >= 1); f35 = 4 if p35 >= 1; p35 = 0 if p35 >= 1
every 0.08 if lamp == 0 and torch == 0 : f36 = max(0, f36 - 1); p36 = p36 + w36 + if(p36 > 0.12, c * 0.018 * p36, 0); g = g + (p36 >= 1); f36 = 4 if p36 >= 1; p36 = 0 if p36 >= 1
every 0.08 if far == 0 : f37 = max(0, f37 - 1); p37 = p37 + w37 + if(p37 > 0.12, c * 0.018 * p37, 0); g = g + (p37 >= 1); f37 = 4 if p37 >= 1; p37 = 0 if p37 >= 1
every 0.08 if far == 0 : f38 = max(0, f38 - 1); p38 = p38 + w38 + if(p38 > 0.12, c * 0.018 * p38, 0); g = g + (p38 >= 1); f38 = 4 if p38 >= 1; p38 = 0 if p38 >= 1
every 0.08 if far == 0 : f39 = max(0, f39 - 1); p39 = p39 + w39 + if(p39 > 0.12, c * 0.018 * p39, 0); g = g + (p39 >= 1); f39 = 4 if p39 >= 1; p39 = 0 if p39 >= 1
every 0.08 if far == 0 : f40 = max(0, f40 - 1); p40 = p40 + w40 + if(p40 > 0.12, c * 0.018 * p40, 0); g = g + (p40 >= 1); f40 = 4 if p40 >= 1; p40 = 0 if p40 >= 1
every 0.08 if far == 0 : f41 = max(0, f41 - 1); p41 = p41 + w41 + if(p41 > 0.12, c * 0.018 * p41, 0); g = g + (p41 >= 1); f41 = 4 if p41 >= 1; p41 = 0 if p41 >= 1
every 0.08 if far == 0 : f42 = max(0, f42 - 1); p42 = p42 + w42 + if(p42 > 0.12, c * 0.018 * p42, 0); g = g + (p42 >= 1); f42 = 4 if p42 >= 1; p42 = 0 if p42 >= 1
every 0.08 if far == 0 : f43 = max(0, f43 - 1); p43 = p43 + w43 + if(p43 > 0.12, c * 0.018 * p43, 0); g = g + (p43 >= 1); f43 = 4 if p43 >= 1; p43 = 0 if p43 >= 1
every 0.08 : c = g; g = 0; beat = beat + 1 if c > 14 and glow == 0; glow = c > 14
when far : f37 = 0; f38 = 0; f39 = 0; f40 = 0; f41 = 0; f42 = 0; f43 = 0
when lamp or torch : f1 = 0; f2 = 0; f3 = 0; f4 = 0; f5 = 0; f6 = 0; f7 = 0; f8 = 0; f9 = 0; f10 = 0; f11 = 0; f12 = 0; f13 = 0; f14 = 0; f15 = 0; f16 = 0; f17 = 0; f18 = 0; f19 = 0; f20 = 0; f21 = 0; f22 = 0; f23 = 0; f24 = 0; f25 = 0; f26 = 0; f27 = 0; f28 = 0; f29 = 0; f30 = 0; f31 = 0; f32 = 0; f33 = 0; f34 = 0; f35 = 0; f36 = 0
)~~~"},
    {"git-of-grudges",
     R"~~~(app git-of-grudges
about Version control for grudges.
size 90 20
colours grey on black
list grudges = "Borrowed the good pan | Mo | Tuesday | left it greasy | returned it scrubbed", "Said 'fine' | Ash | Sunday | meant not fine | said what was meant", "Ate my leftovers | Kit | March | ate the dumplings | left a note and dumplings"
let forgiven = 0
head git log --grudges
row 34 *
box BRANCH: grudges
show grudges 8
end
box DIFF
if count(grudges) > 0
colour yellow
text commit: {cell(grudges, at(grudges), 1)}
colour
text who: {cell(grudges, at(grudges), 2)}
text when: {cell(grudges, at(grudges), 3)}
gap
colour bright red
text - {cell(grudges, at(grudges), 4)}
colour bright green
text + {cell(grudges, at(grudges), 5)}
colour
else
text Nothing to resent. Working tree clean.
end
end
end
foot f = forgive   {forgiven} forgiven
key f : forgiven = forgiven + 1; drop grudges if count(grudges) > 0
)~~~"},
    {"haunted-spreadsheet",
     R"~~~(app haunted-spreadsheet
about A spreadsheet where the numbers are frightened of one cell
size 74
colours black on grey
let cx = 2
let cy = 2
let towel = 0
let dread = 1
let shake = 0
let brave = 0
let dels = 0
let new = 0
let note = "D4 is quiet. Too quiet, say B4 and C3."
calc val = 0
let v21 = 410
let v31 = 410
let v41 = 410
let v51 = 425
let v22 = 12
let v32 = 14
let v42 = 11
let v52 = 19
let v23 = 30
let v33 = 28
let v43 = 33
let v53 = 30
let v24 = 22
let v34 = 25
let v54 = 27
let v25 = 5
let v35 = 0
let v45 = 48
let v55 = 5
let v26 = 9
let v36 = 9
let v46 = 31
let v56 = 9
calc p21 = not towel and 3 <= dread and brave != 21
calc s21 = if(p21, if(shake, pad(v21, 11), pad(" " + v21, 11)), pad(pad(v21, -8), 11))
calc p31 = not towel and 3 <= dread and brave != 31
calc s31 = if(p31, if(shake, pad(v31, 11), pad(" " + v31, 11)), pad(pad(v31, -8), 11))
calc p41 = not towel and 3 <= dread and brave != 41
calc s41 = if(p41, if(shake, "   '" + v41 + "'    ", "    '" + v41 + "'   "), pad(pad(v41, -8), 11))
calc p51 = not towel and 3 <= dread and brave != 51
calc s51 = if(p51, if(shake, pad(v51, -11), pad(v51 + " ", -11)), pad(pad(v51, -8), 11))
calc p22 = not towel and 2 <= dread and brave != 22
calc s22 = if(p22, if(shake, pad(v22, 11), pad(" " + v22, 11)), pad(pad(v22, -8), 11))
calc p32 = not towel and 2 <= dread and brave != 32
calc s32 = if(p32, if(shake, pad(v32, 11), pad(" " + v32, 11)), pad(pad(v32, -8), 11))
calc p42 = not towel and 2 <= dread and brave != 42
calc s42 = if(p42, if(shake, "   '" + v42 + "'    ", "    '" + v42 + "'   "), pad(pad(v42, -8), 11))
calc p52 = not towel and 2 <= dread and brave != 52
calc s52 = if(p52, if(shake, pad(v52, -11), pad(v52 + " ", -11)), pad(pad(v52, -8), 11))
calc p23 = not towel and 2 <= dread and brave != 23
calc s23 = if(p23, if(shake, pad(v23, 11), pad(" " + v23, 11)), pad(pad(v23, -8), 11))
calc p33 = not towel and 1 <= dread and brave != 33
calc s33 = if(p33, if(shake, pad(v33, 11), pad(" " + v33, 11)), pad(pad(v33, -8), 11))
calc p43 = not towel and 1 <= dread and brave != 43
calc s43 = if(p43, if(shake, "   '" + v43 + "'    ", "    '" + v43 + "'   "), pad(pad(v43, -8), 11))
calc p53 = not towel and 1 <= dread and brave != 53
calc s53 = if(p53, if(shake, pad(v53, -11), pad(v53 + " ", -11)), pad(pad(v53, -8), 11))
calc p24 = not towel and 2 <= dread and brave != 24
calc s24 = if(p24, if(shake, pad(v24, 11), pad(" " + v24, 11)), pad(pad(v24, -8), 11))
calc p34 = not towel and 1 <= dread and brave != 34
calc s34 = if(p34, if(shake, pad(v34, 11), pad(" " + v34, 11)), pad(pad(v34, -8), 11))
calc p54 = not towel and 1 <= dread and brave != 54
calc s54 = if(p54, if(shake, pad(v54, -11), pad(v54 + " ", -11)), pad(pad(v54, -8), 11))
calc p25 = not towel and 2 <= dread and brave != 25
calc s25 = if(p25, if(shake, pad(v25, 11), pad(" " + v25, 11)), pad(pad(v25, -8), 11))
calc p35 = not towel and 1 <= dread and brave != 35
calc s35 = if(p35, if(shake, pad(v35, 11), pad(" " + v35, 11)), pad(pad(v35, -8), 11))
calc p45 = not towel and 1 <= dread and brave != 45
calc s45 = if(p45, if(shake, "   '" + v45 + "'    ", "    '" + v45 + "'   "), pad(pad(v45, -8), 11))
calc p55 = not towel and 1 <= dread and brave != 55
calc s55 = if(p55, if(shake, pad(v55, -11), pad(v55 + " ", -11)), pad(pad(v55, -8), 11))
calc p26 = not towel and 2 <= dread and brave != 26
calc s26 = if(p26, if(shake, pad(v26, 11), pad(" " + v26, 11)), pad(pad(v26, -8), 11))
calc p36 = not towel and 2 <= dread and brave != 36
calc s36 = if(p36, if(shake, pad(v36, 11), pad(" " + v36, 11)), pad(pad(v36, -8), 11))
calc p46 = not towel and 2 <= dread and brave != 46
calc s46 = if(p46, if(shake, "   '" + v46 + "'    ", "    '" + v46 + "'   "), pad(pad(v46, -8), 11))
calc p56 = not towel and 2 <= dread and brave != 56
calc s56 = if(p56, if(shake, pad(v56, -11), pad(v56 + " ", -11)), pad(pad(v56, -8), 11))
calc total = if(p21, 0, v21) + if(p31, 0, v31) + if(p41, 0, v41) + if(p51, 0, v51) + if(p22, 0, v22) + if(p32, 0, v32) + if(p42, 0, v42) + if(p52, 0, v52) + if(p23, 0, v23) + if(p33, 0, v33) + if(p43, 0, v43) + if(p53, 0, v53) + if(p24, 0, v24) + if(p34, 0, v34) + if(p54, 0, v54) + if(p25, 0, v25) + if(p35, 0, v35) + if(p45, 0, v45) + if(p55, 0, v55) + if(p26, 0, v26) + if(p36, 0, v36) + if(p46, 0, v46) + if(p56, 0, v56)
calc hid = p21 + p31 + p41 + p51 + p22 + p32 + p42 + p52 + p23 + p33 + p43 + p53 + p24 + p34 + p54 + p25 + p35 + p45 + p55 + p26 + p36 + p46 + p56
calc ref = mid("ABCDE", cx, 1) + cy
calc held = if(cx == 5 and cy == 6, v56, if(cx == 4 and cy == 6, v46, if(cx == 3 and cy == 6, v36, if(cx == 2 and cy == 6, v26, if(cx == 5 and cy == 5, v55, if(cx == 4 and cy == 5, v45, if(cx == 3 and cy == 5, v35, if(cx == 2 and cy == 5, v25, if(cx == 5 and cy == 4, v54, if(cx == 4 and cy == 4, "=???", if(cx == 3 and cy == 4, v34, if(cx == 2 and cy == 4, v24, if(cx == 5 and cy == 3, v53, if(cx == 4 and cy == 3, v43, if(cx == 3 and cy == 3, v33, if(cx == 2 and cy == 3, v23, if(cx == 5 and cy == 2, v52, if(cx == 4 and cy == 2, v42, if(cx == 3 and cy == 2, v32, if(cx == 2 and cy == 2, v22, if(cx == 5 and cy == 1, v51, if(cx == 4 and cy == 1, v41, if(cx == 3 and cy == 1, v31, if(cx == 2 and cy == 1, v21, "(a word. words are fine)"))))))))))))))))))))))))
calc mood = if(cx == 5 and cy == 6 and p56, "trembling. Has heard things.", if(cx == 4 and cy == 6 and p46, "trembling. Has heard things.", if(cx == 3 and cy == 6 and p36, "trembling. Has heard things.", if(cx == 2 and cy == 6 and p26, "trembling. Has heard things.", if(cx == 5 and cy == 5 and p55, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 5 and p45, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 3 and cy == 5 and p35, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 5 and p25, "trembling. Has heard things.", if(cx == 5 and cy == 4 and p54, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 4, if(towel, "asleep under a towel", "looking at you"), if(cx == 3 and cy == 4 and p34, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 4 and p24, "trembling. Has heard things.", if(cx == 5 and cy == 3 and p53, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 3 and p43, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 3 and cy == 3 and p33, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 3 and p23, "trembling. Has heard things.", if(cx == 5 and cy == 2 and p52, "trembling. Has heard things.", if(cx == 4 and cy == 2 and p42, "trembling. Has heard things.", if(cx == 3 and cy == 2 and p32, "trembling. Has heard things.", if(cx == 2 and cy == 2 and p22, "trembling. Has heard things.", if(cx == 5 and cy == 1 and p51, "None", if(cx == 4 and cy == 1 and p41, "None", if(cx == 3 and cy == 1 and p31, "None", if(cx == 2 and cy == 1 and p21, "None", "calm"))))))))))))))))))))))))
colour white on blue
head 1-2-BOO  release 3.1        HOUSEHOLD.WK1        {if(towel, "D4: COVERED", "D4: AWAKE")}
colour black on cyan
text  {ref}: {held}     mood: {mood}
colour black on grey
row 5 12 12 12 12 12
colour black on cyan
text
colour {if(cx == 1, "white on blue", "black on cyan")}
centre A
colour {if(cx == 2, "white on blue", "black on cyan")}
centre B
colour {if(cx == 3, "white on blue", "black on cyan")}
centre C
colour {if(cx == 4, "white on blue", "black on cyan")}
centre D
colour {if(cx == 5, "white on blue", "black on cyan")}
centre E
end
row 5 12 12 12 12 12
colour {if(cy == 1, "white on blue", "black on cyan")}
centre 1
colour {if(cx == 1 and cy == 1, "white on black", "black on white")}
text Rent
colour {if(cx == 2 and cy == 1, "white on black", if(p21, "bright white on magenta", "black on white"))}
text {s21}
colour {if(cx == 3 and cy == 1, "white on black", if(p31, "bright white on magenta", "black on white"))}
text {s31}
colour {if(cx == 4 and cy == 1, "white on black", if(p41, "bright white on magenta", "black on white"))}
text {s41}
co)~~~"
     R"~~~(lour {if(cx == 5 and cy == 1, "white on black", if(p51, "bright white on magenta", "black on white"))}
text {s51}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 1, "white on black", if(p21, "bright white on magenta", "black on white"))}
text {if(p21, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 1, "white on black", if(p31, "bright white on magenta", "black on white"))}
text {if(p31, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 1, "white on black", if(p41, "bright white on magenta", "black on white"))}
text {if(p41, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 1, "white on black", if(p51, "bright white on magenta", "black on white"))}
text {if(p51, if(shake, "      (o_o)", "     (o_o) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 2, "white on blue", "black on cyan")}
centre 2
colour {if(cx == 1 and cy == 2, "white on black", "black on white")}
text Eggs
colour {if(cx == 2 and cy == 2, "white on black", if(p22, "bright white on magenta", "black on white"))}
text {s22}
colour {if(cx == 3 and cy == 2, "white on black", if(p32, "bright white on magenta", "black on white"))}
text {s32}
colour {if(cx == 4 and cy == 2, "white on black", if(p42, "bright white on magenta", "black on white"))}
text {s42}
colour {if(cx == 5 and cy == 2, "white on black", if(p52, "bright white on magenta", "black on white"))}
text {s52}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 2, "white on black", if(p22, "bright white on magenta", "black on white"))}
text {if(p22, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 2, "white on black", if(p32, "bright white on magenta", "black on white"))}
text {if(p32, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 2, "white on black", if(p42, "bright white on magenta", "black on white"))}
text {if(p42, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 2, "white on black", if(p52, "bright white on magenta", "black on white"))}
text {if(p52, if(shake, "      (o_o)", "     (o_o) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 3, "white on blue", "black on cyan")}
centre 3
colour {if(cx == 1 and cy == 3, "white on black", "black on white")}
text Bus
colour {if(cx == 2 and cy == 3, "white on black", if(p23, "bright white on magenta", "black on white"))}
text {s23}
colour {if(cx == 3 and cy == 3, "white on black", if(p33, "bright yellow on red", "black on white"))}
text {s33}
colour {if(cx == 4 and cy == 3, "white on black", if(p43, "bright yellow on red", "black on white"))}
text {s43}
colour {if(cx == 5 and cy == 3, "white on black", if(p53, "bright yellow on red", "black on white"))}
text {s53}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 3, "white on black", if(p23, "bright white on magenta", "black on white"))}
text {if(p23, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 3, "white on black", if(p33, "bright yellow on red", "black on white"))}
text {if(p33, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(cx == 4 and cy == 3, "white on black", if(p43, "bright yellow on red", "black on white"))}
text {if(p43, if(shake, "  (°o°)    ", "   (°o°)   "), "")}
colour {if(cx == 5 and cy == 3, "white on black", if(p53, "bright yellow on red", "black on white"))}
text {if(p53, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 4, "white on blue", "black on cyan")}
centre 4
colour {if(cx == 1 and cy == 4, "white on black", "black on white")}
text Cheese
colour {if(cx == 2 and cy == 4, "white on black", if(p24, "bright white on magenta", "black on white"))}
text {s24}
colour {if(cx == 3 and cy == 4, "white on black", if(p34, "bright yellow on red", "black on white"))}
text {s34}
colour {if(towel, if(cx == 4 and cy == 4, "white on black", "white on brown"), if(shake and dread > 1, "white on red", "bright red on black"))}
centre {if(towel, "▓ towel ▓", if(cx == 4 and cy == 4, "◄ HELLO ►", "? ? ?"))}
colour {if(cx == 5 and cy == 4, "white on black", if(p54, "bright yellow on red", "black on white"))}
text {s54}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 4, "white on black", if(p24, "bright white on magenta", "black on white"))}
text {if(p24, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 4, "white on black", if(p34, "bright yellow on red", "black on white"))}
text {if(p34, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(towel, "white on brown", "bright red on black")}
centre {if(towel, "▓▓▓▓▓▓▓▓▓▓▓", if(shake and dread > 1, " ╲( - )╱ ", "  ( ◉ )  "))}
colour {if(cx == 5 and cy == 4, "white on black", if(p54, "bright yellow on red", "black on white"))}
text {if(p54, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 5, "white on blue", "black on cyan")}
centre 5
colour {if(cx == 1 and cy == 5, "white on black", "black on white")}
text Hats
colour {if(cx == 2 and cy == 5, "white on black", if(p25, "bright white on magenta", "black on white"))}
text {s25}
colour {if(cx == 3 and cy == 5, "white on black", if(p35, "bright yellow on red", "black on white"))}
text {s35}
colour {if(cx == 4 and cy == 5, "white on black", if(p45, "bright yellow on red", "black on white"))}
text {s45}
colour {if(cx == 5 and cy == 5, "white on black", if(p55, "bright yellow on red", "black on white"))}
text {s55}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 5, "white on black", if(p25, "bright white on magenta", "black on white"))}
text {if(p25, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 5, "white on black", if(p35, "bright yellow on red", "black on white"))}
text {if(p35, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(cx == 4 and cy == 5, "white on black", if(p45, "bright yellow on red", "black on white"))}
text {if(p45, if(shake, "  (°o°)    ", "   (°o°)   "), "")}
colour {if(cx == 5 and cy == 5, "white on black", if(p55, "bright yellow on red", "black on white"))}
text {if(p55, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 6, "white on blue", "black on cyan")}
centre 6
colour {if(cx == 1 and cy == 6, "white on black", "black on white")}
text Biscuits
colour {if(cx == 2 and cy == 6, "white on black", if(p26, "bright white on magenta", "black on white"))}
text {s26}
colour {if(cx == 3 and cy == 6, "white on black", if(p36, "bright white on magenta", "black on white"))}
text {s36}
colour {if(cx == 4 and cy == 6, "white on black", if(p46, "bright white on magenta", "black on white"))}
text {s46}
colour {if(cx == 5 and cy == 6, "white on black", if(p56, "bright white on magenta", "black on white"))}
text {s56}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 6, "white on black", if(p26, "bright white on magenta", "black on white"))}
text {if(p26, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 6, "white on black", if(p36, "bright white on magenta", "black on white"))}
text {if(p36, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 6, "white on black", if(p46, "bright white on magenta", "black on white"))}
text {if(p46, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 6, "white on black", if(p56, "bright white on magenta", "black on white"))}
text {if(p56, if(shake, "      (o_o)", "     (o_o) "), "")}
end
colour black on white
text  SUM(B1:E6) = {total}      {if(hid, "(" + hid + " numbers declined to be counted)", "(all numbers present and accounted for)")}
colour black on grey
line
text {note}
colour black on white
text  > {if(new > 0, new, "")}_   {)~~~"
     R"~~~(if(new == 0, "(type digits, then SPACE)", "(SPACE to commit " + new + " to " + ref + ")")}
colour white on blue
button {if(towel, "Lift the towel", "Tea towel on D4")} : do towelit
button Comfort : do comfort
button Delete D4 : do delete
colour black on grey
foot Arrows move. Digits type. SPACE commits. Do not look at D4.
do enter : do set if new > 0
do set : note = "D4 has no value. D4 has intentions." if cx == 4 and cy == 4; note = "Column A is words. Words cannot be harmed." if cx == 1; note = ref + " accepts " + new + ". Quietly, so as not to be heard." if cx > 1 and not (cx == 4 and cy == 4); v21 = floor(new) if cx == 2 and cy == 1; v31 = floor(new) if cx == 3 and cy == 1; v41 = floor(new) if cx == 4 and cy == 1; v51 = floor(new) if cx == 5 and cy == 1; v22 = floor(new) if cx == 2 and cy == 2; v32 = floor(new) if cx == 3 and cy == 2; v42 = floor(new) if cx == 4 and cy == 2; v52 = floor(new) if cx == 5 and cy == 2; v23 = floor(new) if cx == 2 and cy == 3; v33 = floor(new) if cx == 3 and cy == 3; v43 = floor(new) if cx == 4 and cy == 3; v53 = floor(new) if cx == 5 and cy == 3; v24 = floor(new) if cx == 2 and cy == 4; v34 = floor(new) if cx == 3 and cy == 4; v54 = floor(new) if cx == 5 and cy == 4; v25 = floor(new) if cx == 2 and cy == 5; v35 = floor(new) if cx == 3 and cy == 5; v45 = floor(new) if cx == 4 and cy == 5; v55 = floor(new) if cx == 5 and cy == 5; v26 = floor(new) if cx == 2 and cy == 6; v36 = floor(new) if cx == 3 and cy == 6; v46 = floor(new) if cx == 4 and cy == 6; v56 = floor(new) if cx == 5 and cy == 6; new = 0
do towelit : towel = 1 - towel; note = if(towel, "Towel on. D4 thinks it is night. All numbers return and deny everything.", "Towel off. D4 noticed who did that.")
do comfort : brave = cx * 10 + cy; note = "You tell " + ref + " it is a very good number. It believes you for 8 seconds."; after 8 brave = 0
do delete : dels = dels + 1; dread = min(2, dread + 1); note = if(dels == 1, "Press DEL again to confirm. D4 is reading this.", if(dels == 2, "D4 has deleted the word 'Delete' from its own file. Fear radius: 2.", "D4: =NO()"))
every 0.4 if not towel : shake = 1 - shake
every 25 if not towel and dread < 2 : dread = 2; note = "D4 has grown. More numbers have noticed."
key up : cy = max(1, cy - 1)
key down : cy = min(6, cy + 1)
key left : cx = max(1, cx - 1)
key right : cx = min(5, cx + 1)
key 0 : new = new * 10 + 0 if new < 1000
key 1 : new = new * 10 + 1 if new < 1000
key 2 : new = new * 10 + 2 if new < 1000
key 3 : new = new * 10 + 3 if new < 1000
key 4 : new = new * 10 + 4 if new < 1000
key 5 : new = new * 10 + 5 if new < 1000
key 6 : new = new * 10 + 6 if new < 1000
key 7 : new = new * 10 + 7 if new < 1000
key 8 : new = new * 10 + 8 if new < 1000
key 9 : new = new * 10 + 9 if new < 1000
key space : do enter
)~~~"},
    {"hotel-keys",
     R"~~~(app hotel-keys
about The key rack behind the desk.
size 64
colours yellow on brown
let k1 = 0
let k2 = 0
let k3 = 1
let k4 = 0
let k5 = 0
let k6 = 0
let k7 = 0
let k8 = 1
let k9 = 0
let k10 = 0
let k11 = 0
let k12 = 0
part room n
if k$n == 1
colour bright white on red
box Room $n
centre out
button Key $n : k$n = 0
end
colour
else
colour black on green
box Room $n
centre in
button Key $n : k$n = 1
end
colour
end
end
colour black on bright yellow
head ♦ HOTEL MARGINAL ♦ please leave your key
colour
row
use room 1
use room 2
use room 3
use room 4
end
row
use room 5
use room 6
use room 7
use room 8
end
row
use room 9
use room 10
use room 11
use room 12
end
gap
button All back : k1 = 0; k2 = 0; k3 = 0; k4 = 0; k5 = 0; k6 = 0; k7 = 0; k8 = 0; k9 = 0; k10 = 0; k11 = 0; k12 = 0
foot {k1 + k2 + k3 + k4 + k5 + k6 + k7 + k8 + k9 + k10 + k11 + k12} out
)~~~"},
    {"keep-off-the-grass",
     R"~~~(app Keep off the grass
about A lawn, a path laid by a committee, and the people who have to get to places
size 80 50
colours green on black
let who = ""
let l1 = ""
let l2 = ""
let l3 = ""
let night = 0
let paving = 0
colour {if(night, "bright cyan on blue", "white on green")}
head KEEP OFF THE GRASS
colour
map park
oRRRRRRRRRRoooooooooooooooooooooooooooooooooooRW78RRooooooooooooRRRRRRRRRRRRoo
oMMMMMMMMMMoooooooooooooooooooooooooooooooooooMMKMMMooooooooooooMMMMMMMMMMMMoo
oMMMAAMMMMMooooooooooooooooooooooooooooooooooooo=oooooooooooooooMMMMMBBMMMMMoo
oooo==oooooooooooooooooooooooooooooooooooooooooo=oooooooooooooooooooo==ooooooo
oooo======================================================================oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==ooooooooooooooooooooooooooooooooooTooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==ooooooooooooooTTooooooooooooooooooooooooooooooooooooooooTToooooooo==oooo
oooo==ooooooooooooooTToooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==ooooooooToooooooooooooooooooooooooooooooooooooooooTTTooooooooooooo==oooo
oooo==ooooooooooooooooooooooooooooooooooooooooooooooooooTToooooooooooooo==oooo
oooo==oooooooooooooooooooooooooTTooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooToooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo==ooooooooooooooooooooooooooooooooooooooooooooTooooooooooooooooooooo==oooo
oooo==oooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooo==oooo
oooo======================================================================oooo
ooooooo==oooooooooooooooooooooooooo=oooooooooooooooooooooooooooooooo==oooooooo
oRRRRRRCCRRRRoooooooooooooooooooooo=oooooooooooooooooooooooooooRRRRRDDRRRRRRoo
oMMMMMMMMMMMMooooooooooooooooooooRRHRRRooooooooooooooooooooooooMMMMMMMMMMMMMoo
oMMMMMMMMMMMMooooooooooooooooooooW98MMMooooooooooooooooooooooooMMMMMMMMMMMMMoo
oMMMMMMMMMMMMooooooooooooooooooooMMMMMMooooooooooooooooooooooooMMMMMMMMMMMMMoo
end
tile o green on black "▒" any slow 9 : leave ";" if by == "w" or by == "v"
tile , green on black "▒" any slow 1.25 : leave ";" if by == "w" or by == "v"; leave if(paving, "=", "-") if chance(if(paving, 100, 40))
tile - brown on green "▒" any slow 1.08 : leave ";" if by == "w" or by == "v"; leave if(paving, "=", ":") if chance(if(paving, 100, 40))
tile : brown on black "▓" any slow 1 : leave ";" if by == "w" or by == "v"
tile ; brown on black "█" slow 1
tile = grey on black "█" slow 1
tile n blue on black "░" slow 3
tile p dark grey on black "█" slow 2
tile T bright green on black "♣" solid
tile R bright red on red "▀" solid
tile M red on black "▒" solid
tile x white on black "╫" solid
tile 1 black on white "K" solid
tile 2 black on white "E" solid
tile 3 black on white "P" solid
tile 4 black on white "O" solid
tile 5 black on white "F" solid
tile 6 black on white "!" solid
tile W white on red "W" solid
tile 7 white on red "I" solid
tile 8 white on red "B" solid
tile 9 white on red "O" solid
tile A black on yellow "∩" solid : become pick("b", "c", "d")
tile B black on yellow "∩" solid : become pick("a", "c", "d")
tile C black on yellow "∩" solid : become pick("a", "b", "d")
tile D black on yellow "∩" solid : become pick("a", "b", "c")
tile H black on yellow "∩" solid : become "w"
tile K black on bright magenta "∩" solid : become "v" if night == 0
tile a bright cyan "☻" seek "A" 0.07
tile b bright red "☻" seek "B" 0.07
tile c white "☻" seek "C" 0.07
tile d yellow "☻" seek "D" 0.07
tile w black on bright cyan "☻" seek "K" 0.08
tile v black on bright cyan "☻" seek "H" 0.08
every 1 if night == 0 : swap park ":" "-" 1; swap park "-" "," 2
start : do people; after 1.0 do b0; after 6.4 do b1; after 8.4 do b2; after 11.0 do b3; after 15.5 do b4; after 19.4 do b5; after 22.4 do b6; after 28.5 do b7; after 32.0 do b8; after 37.0 do b9; after 42.0 do b10; after 47.5 do b11; after 55.0 do b12; after 61.5 do b13; after 65.5 do b14; after 68.0 do b15
do b0 : who = "wob"; l1 = "The path is done."; l2 = "It goes all the way"; l3 = "round."
do b1 : who = "wib"; l1 = "round what?"; l2 = ""; l3 = ""
do b2 : who = "wob"; l1 = "The grass."; l2 = ""; l3 = ""
do b3 : who = ""; l1 = ""; l2 = ""; l3 = ""; do late
do b4 : who = "wob"; l1 = "Somebody has walked"; l2 = "on the grass."; l3 = ""
do b5 : who = "wib"; l1 = "everybody has."; l2 = ""; l3 = ""
do b6 : who = "wob"; l1 = "I have put up"; l2 = "a sign."; l3 = ""; do sign
do b7 : who = "wib"; l1 = "they've gone round"; l2 = "it."; l3 = ""
do b8 : who = "wob"; l1 = "I have put up"; l2 = "a fence."; l3 = ""; do fence
do b9 : who = "wib"; l1 = "now they say good"; l2 = "morning in the gap."; l3 = ""
do b10 : who = "wib"; l1 = "they aren't being"; l2 = "bad. they're going"; l3 = "home."
do b11 : who = "wob"; l1 = "Then I put the path"; l2 = "in the wrong place."; l3 = ""; do pave
do b12 : who = "wib"; l1 = "what's this one?"; l2 = "from your hut"; l3 = "to my door?"; do night
do b13 : who = "wob"; l1 = "I was checking"; l2 = "the grass."; l3 = ""
do b14 : who = "wib"; l1 = "every night?"; l2 = ""; l3 = ""
do b15 : who = "wob"; l1 = "It is a lot"; l2 = "of grass."; l3 = ""
do people : make park "a" 8 28; make park "b" 10 4; make park "c" 12 28; make park "d" 14 4; make park "a" 16 28; make park "b" 18 4; make park "c" 20 28; make park "d" 22 4; make park "a" 24 28; make park "b" 26 4; make park "c" 28 28; make park "d" 30 4; make park "a" 32 28; make park "b" 34 4; make park "c" 36 28; make park "d" 38 4; make park "a" 40 28; make park "b" 42 4; make park "c" 44 28; make park "d" 46 4; make park "a" 48 28; make park "b" 50 4; make park "c" 52 28; make park "d" 54 4; make park "a" 56 28; make park "b" 58 4; make park "c" 60 28; make park "d" 62 4; make park "a" 64 28; make park "b" 66 4; make park "c" 68 28; make park "d" 70 4; make park "a" 72 28; make park "b" 74 4; make park "w" 36 30
do late : swap park "o" ","
do sign :  make park "1" 38 15; make park "2" 39 15; make park "2" 40 15; make park "3" 41 15; make park "4" 38 16; make park "5" 39 16; make park "5" 40 16; make park "6" 41 16
do fence : make park "x" 1 13; make park "x" 2 13; make park "x" 3 13; make park "x" 4 13; make park "x" 5 13; make park "x" 6 13; make park "x" 7 13; make park "x" 8 13; make park "x" 9 13; make park "x" 10 13; make park "x" 11 13; make park "x" 12 13; make park "x" 13 13; make park "x" 14 13; make park "x" 15 13; make park "x" 16 13; make park "x" 17 13; make park "x" 18 13; make park "x" 19 13; make park "x" 20 13; make park "x" 21 13; make park "x" 22 13; make park "x" 23 13; make park "x" 24 13; make park "x" 25 13; make park "x" 26 13; make park "x" 27 13; make park "x" 28 13; make park "x" 29 13; make park "x" 30 13; make park "x" 31 13; make park "x" 32 13; make park "x" 33 13; make park "x" 34 13; make park "x" 35 13; make park "x" 36 13; make park "x" 40 13; make park "x" 41 13; make park "x" 42 13; make park "x" 43 13; make park "x" 44 13; make park "x" 45 13; make park "x" 46 13; )~~~"
     R"~~~(make park "x" 47 13; make park "x" 48 13; make park "x" 49 13; make park "x" 50 13; make park "x" 51 13; make park "x" 52 13; make park "x" 53 13; make park "x" 54 13; make park "x" 55 13; make park "x" 56 13; make park "x" 57 13; make park "x" 58 13; make park "x" 59 13; make park "x" 60 13; make park "x" 61 13; make park "x" 62 13; make park "x" 63 13; make park "x" 64 13; make park "x" 65 13; make park "x" 66 13; make park "x" 67 13; make park "x" 68 13; make park "x" 69 13; make park "x" 70 13; make park "x" 71 13; make park "x" 72 13; make park "x" 73 13; make park "x" 74 13; make park "x" 75 13; make park "x" 76 13; make park "x" 77 13; make park "x" 78 13
do pave : paving = 1; swap park "x" ","; swap park "=" "," ; swap park "1" ","; swap park "2" ","; swap park "3" ","; swap park "4" ","; swap park "5" ","; swap park "6" ","; swap park ":" "="; swap park "-" ","
do night : night = 1; swap park "a" ""; swap park "b" ""; swap park "c" ""; swap park "d" ""; swap park "w" ""; swap park "v" ""; swap park "," "n"; swap park "-" "n"; swap park ":" "n"; swap park "=" "p"; after 1.2 make park "w" 36 31
gap
gap
colour {if(who == "wib", "bright magenta", "bright cyan")}
big {l1}
big {l2}
big {l3}
)~~~"},
    {"last-times",
     R"~~~(app Last times
about Departures: the last time of each thing, after it has left. Space is the next one, h holds, s sits
size 80 50
colours yellow on black
let a = ""
let b = ""
let c = ""
let d = ""
let n = 0
let hold = 0
let wx = 62
let still = 0
head DEPARTURES                                                         PLATFORM 2
gap
colour yellow
big {a}
gap
big {b}
gap
colour white
big {c}
gap
big {d}

do clear : flip a = ""; flip b = ""; flip c = ""; flip d = ""
do one : flip a = "The last carry"; flip b = "asleep to bed"; flip c = "Left 19:42"; flip d = "Not announced"
do two : flip a = "The last 'are we"; flip b = "nearly there?'"; flip c = "Left a back seat"; flip d = "Told to hush"
do three : flip a = "The last 'mind how"; flip b = "you go'"; flip c = "Left a doorstep"; flip d = "Waving"
do button : hold = 1; after 0.6 hold = 0; flip a = "This button"; flip b = "is not connected"; flip c = "to anything"; flip d = ""
do sit : still = 1
do none : flip a = "No departures"; flip b = "at present"; flip c = ""; flip d = ""
do next : n = n % 4 + 1; do one if n == 1; do two if n == 2; do three if n == 3; do none if n == 4

every 0.1 if still and wx > 37 : wx = wx - 1
start : after 6 do next if n == 0
key space : do next
key h : do button
key s : do sit

colour dark gray
at 1 45
text ══════════════════════════════════════════════════════════════════════════════
at 1 18
text ══════════════╤════════════════════════════════════════════════╤══════════════
colour brown
at 20 40
art
╔════════════════════════════╗
╚═╤════════════════════════╤═╝
  │                        │
  │                        │
  ┴                        ┴
end
colour {if(hold, "white on red", "bright red")}
at 5 34
art
╭──────╮
│ HOLD │
│ (  ) │
╰──┬┬──╯
end
colour bright red
at 8 38
art
││
││
││
││
││
││
┴┴
end
colour cyan
at 12 40
art
  ╭──╮
┌─┴──┴─┐
│ ──── │
│      │
└──────┘
end
colour bright magenta
at 23 31
art
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    ◡    │
└────┬────┘
     │
     │
     │
     │
 ┌───┴───┐
 │       │
 │       │
 │       │
 ┘       └
end
colour yellow
if wx > 37
at {wx} 31
art
╭─┐     ╭─┐
│○│     │◕│
│ └─────┘ │
│    ─    │
└────┬────┘
     │
     │
     │
     │
     │
 ╱───┴───╲
 │       │
 │       │
 ┘       └
end
end
if wx == 37
at 37 31
art
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    ─    │
└────┬────┘
     │
     │
     │
     │
 ┌───┴───┐
 │       │
 │       │
 │       │
 ┘       └
end
end
)~~~"},
    {"lawn-green",
     R"~~~(app lawn-green
about Setup for installing a lawn.
size 72 20
colours black on bright green
let p = 0
let on = 0
colour white on green
head LAWNSOFT SETUP v1.0
colour black on bright green
gap
colour blue on bright cyan
box INSTALL YOUR LAWN
centre {if(p >= 100, "Lawn installed. Keep off.", if(on, "Unpacking " + if(p < 25, "SOIL.DAT", if(p < 50, "SEEDS.PAK", if(p < 75, "BLADES.BIN", "DAISIES.DLL"))), "Press Install to begin."))}
gap
colour bright green on green
meter p of 100
colour blue on bright cyan
centre {p}%
gap
colour white on blue
button Install : on = 1 if p < 100
colour blue on bright cyan
end
colour black on bright green
art
  \|/  ,  \|/ ,  \|/  ,  \|/  ,  \|/ ,  \|/  ,  \|/  ,  \|/ ,  \|/
 \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|//
end
foot Do not switch off your garden.
every 0.3 if on and p < 100 : p = p + 5
)~~~"},
    {"letter-from-the-sea-floor",
     R"~~~(app letter-from-the-seafloor
about Not a program. A letter from the bottom of the sea. It writes itself, and it can hear you.
size 100 32
colours bright cyan on black
let pg = 1
let n = 0
let f = 0
let fx = 0
let gx = 90
let by = 22
let wait = 0
let w = ""
let ans = ""
let an = 0
let r = ""
let l1_0 = "Dear you, up there, being dry,"
let l1_1 = ""
let l1_2 = "I am writing from the bottom, where it is"
let l1_3 = "four degrees and nobody has a Monday."
let l1_4 = "The pen is an urchin spine. It is still"
let l1_5 = "attached to the urchin. He has agreed."
let l1_6 = "You are reading by the light of a fish"
let l1_7 = "with terrible teeth. Do not mention them."
let l1_8 = ""
let l2_0 = "News from down here."
let l2_1 = ""
let l2_2 = "The anchor you lost has been made mayor."
let l2_3 = "Your left flip-flop is doing well and now"
let l2_4 = "has barnacles of its own. An octopus read"
let l2_5 = "your postcard eight times, once per arm,"
let l2_6 = "and would like to know what a 'car' is."
let l2_7 = "I told him it is a dry crab with a radio."
let l2_8 = ""
let l3_0 = "I am not asking you to come down."
let l3_1 = "You would be very bad at it."
let l3_2 = ""
let l3_3 = "Only: next time you stand at the edge in"
let l3_4 = "your socks, say something to the water."
let l3_5 = "It takes eleven years to arrive. I will"
let l3_6 = "still be here, getting slightly wetter."
let l3_7 = ""
let l3_8 = "               yours,  THE SEA FLOOR"
calc t0 = if(pg == 1, l1_0, if(pg == 2, l2_0, l3_0))
calc t1 = if(pg == 1, l1_1, if(pg == 2, l2_1, l3_1))
calc t2 = if(pg == 1, l1_2, if(pg == 2, l2_2, l3_2))
calc t3 = if(pg == 1, l1_3, if(pg == 2, l2_3, l3_3))
calc t4 = if(pg == 1, l1_4, if(pg == 2, l2_4, l3_4))
calc t5 = if(pg == 1, l1_5, if(pg == 2, l2_5, l3_5))
calc t6 = if(pg == 1, l1_6, if(pg == 2, l2_6, l3_6))
calc t7 = if(pg == 1, l1_7, if(pg == 2, l2_7, l3_7))
calc t8 = if(pg == 1, l1_8, if(pg == 2, l2_8, l3_8))
calc total = if(pg == 1, 264, if(pg == 2, 262, 254))
colour bright cyan on blue
if f % 2 == 0
art
~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~
end
else
art
~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~~~~^~
end
end
colour blue on black
art
  ≈      ≈≈        ≈          ≈     ≈≈≈       ≈        ≈≈          ≈       ≈     ≈≈       ≈ 
end
colour bright cyan on black
colour bright white on black
at 27 4 46 1
text {mid(t0, 1, max(0, n - (0)))}
at 27 5 46 1
text {mid(t1, 1, max(0, n - (0 + len(t0))))}
at 27 6 46 1
text {mid(t2, 1, max(0, n - (0 + len(t0) + len(t1))))}
at 27 7 46 1
text {mid(t3, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2))))}
at 27 8 46 1
text {mid(t4, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2) + len(t3))))}
at 27 9 46 1
text {mid(t5, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2) + len(t3) + len(t4))))}
at 27 10 46 1
text {mid(t6, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2) + len(t3) + len(t4) + len(t5))))}
at 27 11 46 1
text {mid(t7, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2) + len(t3) + len(t4) + len(t5) + len(t6))))}
at 27 12 46 1
text {mid(t8, 1, max(0, n - (0 + len(t0) + len(t1) + len(t2) + len(t3) + len(t4) + len(t5) + len(t6) + len(t7))))}
colour dark grey on black
at 45 14 20 1
text · {pg} of 3 ·
colour bright magenta on black
at 27 16 46 2
text {mid(ans, 1, an)}
colour green on black
at 3 11 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 12 3 1
text {if(f % 2 == 0, " (", ")")}
at 3 13 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 14 3 1
text {if(f % 2 == 0, " (", ")")}
at 3 15 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 16 3 1
text {if(f % 2 == 0, " (", ")")}
at 3 17 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 18 3 1
text {if(f % 2 == 0, " (", ")")}
at 3 19 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 20 3 1
text {if(f % 2 == 0, " (", ")")}
at 3 21 3 1
text {if(f % 2 == 0, ")", " (")}
at 3 22 3 1
text {if(f % 2 == 0, " (", ")")}
colour bright green on black
at 9 16 3 1
text {if(f % 2 == 0, " (", ")")}
at 9 17 3 1
text {if(f % 2 == 0, ")", " (")}
at 9 18 3 1
text {if(f % 2 == 0, " (", ")")}
at 9 19 3 1
text {if(f % 2 == 0, ")", " (")}
at 9 20 3 1
text {if(f % 2 == 0, " (", ")")}
at 9 21 3 1
text {if(f % 2 == 0, ")", " (")}
at 9 22 3 1
text {if(f % 2 == 0, " (", ")")}
colour green on black
at 15 19 3 1
text {if(f % 2 == 0, ")", " (")}
at 15 20 3 1
text {if(f % 2 == 0, " (", ")")}
at 15 21 3 1
text {if(f % 2 == 0, ")", " (")}
at 15 22 3 1
text {if(f % 2 == 0, " (", ")")}
colour bright green on black
at 86 9 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 10 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 11 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 12 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 13 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 14 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 15 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 16 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 17 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 18 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 19 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 20 3 1
text {if(f % 2 == 0, ")", " (")}
at 86 21 3 1
text {if(f % 2 == 0, " (", ")")}
at 86 22 3 1
text {if(f % 2 == 0, ")", " (")}
colour green on black
at 93 15 3 1
text {if(f % 2 == 0, ")", " (")}
at 93 16 3 1
text {if(f % 2 == 0, " (", ")")}
at 93 17 3 1
text {if(f % 2 == 0, ")", " (")}
at 93 18 3 1
text {if(f % 2 == 0, " (", ")")}
at 93 19 3 1
text {if(f % 2 == 0, ")", " (")}
at 93 20 3 1
text {if(f % 2 == 0, " (", ")")}
at 93 21 3 1
text {if(f % 2 == 0, ")", " (")}
at 93 22 3 1
text {if(f % 2 == 0, " (", ")")}
colour bright yellow on black
at {fx} 3
art
><(((°>
end
colour bright red on black
at {gx} 14
art
<°)))><
end
colour bright cyan on black
at 80 {by} 1 1
text °
at 82 {if(by > 6, by - 4, by + 12)} 1 1
text o
at 20 {if(by > 10, by - 7, by + 9)} 1 1
text ∙
colour {if(f % 4 < 2, "bright yellow on black", "brown on black")}
at 70 17
art
  ☼
   \
end
colour bright magenta on black
at 71 19
art
    ▄▄█████▄▄     ▄
  ▄██ ◉ ██████▄ ▄██
  ▀▀▼▼▼▼▀██████████
  ▄▲▲▲▲▲▄█████▀ ▀██
    ▀▀▀▀▀▀▀▀       ▀
end
colour yellow on black
at 1 24
art
▁▁▂▃▂▁▁▁▁▁▂▂▁▁▁▁★▁▁▁▂▄▅▄▂▁▁▁▁▁▁▁▂▁▁▁▁▁@▁▁▁▁▂▃▃▂▁▁▁▁▁▁▁▁▁★▁▁▁▁▂▂▁▁▁▁▁▁▁▂▄▂▁▁▁▁▁▂▂▁▁▁▁▁▁▁▁▂▂▂▁
end
colour black on yellow
at 1 25 100 1
text {pad("  " + if(w == "", "(the sand here will take writing)", "you wrote:  " + w), 100)}
colour bright yellow on black
at 1 27 98
field r write in the sand, then Enter : do send
colour dark grey on black
at 1 29 98 1
centre Enter on bare sand turns the page. The letter turns it anyway, when it is ready.
every 0.06 if n < total : n = n + 1
every 0.06 if an < len(ans) : an = an + 1
every 0.5 : f = f + 1; by = by - 1; do bub if by < 4
do bub : by = 22
every 0.2 : fx = fx + 1; gx = gx - 1; do fa if fx > 92; do fb if gx < 1
do fa : fx = 0
do fb : gx = 90
every 1 if n >= total : wait = wait + 1; do turn if wait >= 12
do turn : pg = pg % 3 + 1; n = 0; wait = 0; ans = ""; an = 0
do send : do turn if r == ""; do hear if r != ""
do hear : w = r; an = 0; wait = 0; do h1 if has(lower(r), "miss"); do h2 if has(lower(r), "hello") and not has(lower(r), "miss"); do h3 if has(r, "?"); do h4 if not has(lower(r), "miss") and not has(lower(r), "hello") and not has(r, "?"); clear r
do h1 : ans = "P.S. Missing is what I do all day. Sit by me. Well. Sit above me."
do h2 : ans = "P.S. Hello! It arrived early. A crab is reading it aloud, badly."
do h3 : ans = "P.S. A question. I put it to the whelk. He is thinking until spring."
do h4 : ans = "P.S. Got it. I have put it under a rock, where the good ones go."
)~~~"},
    {"lighthouse",
     R"~~~(app Lighthouse
about A lighthouse keeper's panel
size 70
colours blues
list waves = "2", "3", "5", "6", "7", "6", "5", "3", "2", "1"
list tide = "2", "3", "5", "6", "7", "6", "5", "3", "2", "1", "2", "3"
let lamp = "on"
let beam = "======"
let ships = 4
let t = 2
every 1 : lamp = if(lamp == "on", "off", "on"); beam = if(lamp == "on", "======", "      "); t = t + 1; add tide item(waves, t % 10 + 1); limit tide 24
every 4 : ships = random(1, 9)
head THE LIGHT ON GANNET ROCK
row 30 *
box Tower
art
           _
          /_\
  {beam} |(O)| {beam}
          ===
          | |
          |_|
         /   \
         |[] |
        /     \
   ~^~~/_______\~~^~
  ~~^~~~~^~~~~~^~~~~~
end
end
box Readings
text Lamp: {lamp}
text Ships: {ships}
gap
box Tide
chart tide 7
end
button Ring bell : say "3 ships looked up"
end
end
foot Trim the wick. Count the ships.
)~~~"},
    {"moon-calendar",
     R"~~~(app moon-calendar
about A month of thirty days on the moon.
size 80
colours yellow on magenta
let d = 1
part day n
button {if(d == $n, "*$n", "$n")} : d = $n
end
colour bright white on blue
head ☼ THE MOON CALENDAR · month of Crumble ☼
colour
row 54 *
box Month
colour bright cyan
row
text Mo
text Tu
text We
text Th
text Fr
text Sa
text Su
end
colour black on bright yellow
row
gap
gap
use day 1
use day 2
use day 3
use day 4
use day 5
end
row
use day 6
use day 7
use day 8
use day 9
use day 10
use day 11
use day 12
end
row
use day 13
use day 14
use day 15
use day 16
use day 17
use day 18
use day 19
end
row
use day 20
use day 21
use day 22
use day 23
use day 24
use day 25
use day 26
end
row
use day 27
use day 28
use day 29
use day 30
gap
gap
gap
end
colour
end
colour black on bright green
box The day
big {d}
line
text {if(d == 13, "Do not iron", "Nothing. Lovely.")}
gap
button ◄ Day before : d = max(1, d - 1)
button Day after ► : d = min(30, d + 1)
end
colour
end
)~~~"},
    {"moth-radar",
     R"~~~(app moth-radar
about Air traffic control for moths, with one lamp
size 100
colours bright cyan on black
let lamp = 1
let cleared = ""
let landed = 0
let bumps = 0
list radio = "TOWER: One lamp. Four moths. One at a time, please.", "GERALD: What lamp. Oh. THE lamp."
let doneA = 0
calc distA = abs(x(scope, "A") - x(scope)) / 2 + abs(y(scope, "A") - y(scope))
calc dista = abs(x(scope, "a") - x(scope)) / 2 + abs(y(scope, "a") - y(scope))
calc stA = if(doneA, "ON THE LAMP", if(cleared == "A", "FINAL APPROACH " + floor(dista) + " m", "HOLDING at " + floor(distA) + " m"))
let doneB = 0
calc distB = abs(x(scope, "B") - x(scope)) / 2 + abs(y(scope, "B") - y(scope))
calc distb = abs(x(scope, "b") - x(scope)) / 2 + abs(y(scope, "b") - y(scope))
calc stB = if(doneB, "ON THE LAMP", if(cleared == "B", "FINAL APPROACH " + floor(distb) + " m", "HOLDING at " + floor(distB) + " m"))
let doneC = 0
calc distC = abs(x(scope, "C") - x(scope)) / 2 + abs(y(scope, "C") - y(scope))
calc distc = abs(x(scope, "c") - x(scope)) / 2 + abs(y(scope, "c") - y(scope))
calc stC = if(doneC, "ON THE LAMP", if(cleared == "C", "FINAL APPROACH " + floor(distc) + " m", "HOLDING at " + floor(distC) + " m"))
let doneD = 0
calc distD = abs(x(scope, "D") - x(scope)) / 2 + abs(y(scope, "D") - y(scope))
calc distd = abs(x(scope, "d") - x(scope)) / 2 + abs(y(scope, "d") - y(scope))
calc stD = if(doneD, "ON THE LAMP", if(cleared == "D", "FINAL APPROACH " + floor(distd) + " m", "HOLDING at " + floor(distD) + " m"))
colour black on bright cyan
head ◄ MOTH APPROACH CONTROL ►      one lamp · runway 40 watts      landed {landed}/4   bumps {bumps}
colour
row 51 *
box SCOPE
map scope
###############################################
###############:::::,,,|,,,:::::###############
###########:::,,,,,,,,,|,,,,,,,,,:::###########
#########::,,,,,,,,,,,,|,,,,,,,,,,,,::#########
#######::,,,,,,,,,,:::::::::,,,,,,,,,,::#######
#####::,,,,,,,,:::,,,,,|,,,,,:::,,,,,B,,::#####
####::,,,A,,,::,,,,,,,,|,,,,,,,,::,,,,,,,::####
###::,,,,,,::,,,,,,,,,,|,,,,,,,,,,::,,,,,,::###
###:,,,,,,::,,,,,,,:::,|,:::,,,,,,,::,,,,,,:###
##::,,,,,::,,,,,,::,,,,|,,,,::,,,,,,::,,,,,::##
##:,,,,,,:,,,,,,::,,,,,|,,,,,::,,,,,,:,,,,,,:##
##:-,-,-,:,-,-,-:-,-,-,@,-,-,-:-,-,-,:,-,-,-:##
##:,,,,,,:,,,,,,::,,,,,|,,,,,::,,,,,,:,,,,,,:##
##::,,,,,::,,,,,,::,,,,|,,,,::,,,,,,::,,,,,::##
###:,,,,,,::,,,,,,,:::,|,:::,,,,,,,::,,,,,,:###
###::,,,,,,::,,,,,,,,,,|,,,,,,,,,,::,,,,,,::###
####::,,,,,,,::,,,,,,,,|,,,,,,,,::,,,,,,,::####
#####::,,,,D,,,:::,,,,,|,,,,,:::,,,C,,,,::#####
#######::,,,,,,,,,,:::::::::,,,,,,,,,,::#######
#########::,,,,,,,,,,,,|,,,,,,,,,,,,::#########
###########:::,,,,,,,,,|,,,,,,,,,:::###########
###############:::::,,,|,,,:::::###############
###############################################
end
end
box FLIGHT STRIPS
colour {if(doneA, "black on green", if(cleared == "A", "black on yellow", "white on blue"))}
text [G] MTH 1  GERALD · Big. Furry.
text     {stA}
colour
row
button Clear Gerald : do clearA
button Hold Gerald : do holdA
end
colour {if(doneB, "black on green", if(cleared == "B", "black on yellow", "white on blue"))}
text [B] MTH 2  BRENDA · Has been here before.
text     {stB}
colour
row
button Clear Brenda : do clearB
button Hold Brenda : do holdB
end
colour {if(doneC, "black on green", if(cleared == "C", "black on yellow", "white on blue"))}
text [D] MTH 3  DUSTY · Mostly powder.
text     {stC}
colour
row
button Clear Dusty : do clearC
button Hold Dusty : do holdC
end
colour {if(doneD, "black on green", if(cleared == "D", "black on yellow", "white on blue"))}
text [K] MTH 4  KEITH · Thinks he is a wasp.
text     {stD}
colour
row
button Clear Keith : do clearD
button Hold Keith : do holdD
end
colour {if(lamp, "black on yellow", "white on dark grey")}
button LAMP {if(lamp, "ON ☼", "OFF ○")} : do flick
if lamp
colour yellow
art centre
   \   |   /
     .---.
 -- ( ☼☼☼ ) --
     '-|-'
       |
     __|__
end
else
colour dark grey
art centre

     .---.
    (     )
     '-|-'
       |
     __|__
end
end
colour
end
end
box RADIO
tint TOWER: bright yellow
tint PANIC bright red
feed radio 4
end
colour black on bright cyan
foot Arrows carry the lamp. Regulations advise against carrying the lamp.
colour
tile # dark grey on black " " solid
tile , dark grey on black " "
tile - dark grey on black "·"
tile | dark grey on black "·"
tile : green on black "·"
tile @ black on yellow "☼"
tile A bright white "G" wander 0.8 : do bumpA if lamp
tile a black on yellow "G" chase 0.6 : do landA
do clearA : add radio "TOWER: Negative, Gerald. You are already on it." if doneA; add radio "TOWER: Negative. The lamp is off. It is just a shape." if not lamp and not doneA; add radio "TOWER: Hold, Gerald. The lamp is taken." if lamp and cleared != "" and cleared != "A" and not doneA; do goA if lamp and cleared == "" and not doneA
do goA : cleared = "A"; swap scope "A" "a"; add radio "TOWER: Gerald, cleared to bonk. Lamp, runway 40W."
do holdA : add radio "GERALD: Holding. Reluctantly. Around what, though." if cleared == "A"; swap scope "a" "A"; cleared = "" if cleared == "A"
do landA : swap scope "a" ","; doneA = 1; landed = landed + 1; cleared = ""; add radio "GERALD: Landed. I am never leaving."; say "All four moths are on one lamp. The lamp is now mostly moth. Good night." if landed == 4
do bumpA : bumps = bumps + 1; add radio "PANIC: Gerald has bumped the lamp without clearance."
tile B bright white "B" wander 0.8 : do bumpB if lamp
tile b black on yellow "B" chase 0.6 : do landB
do clearB : add radio "TOWER: Negative, Brenda. You are already on it." if doneB; add radio "TOWER: Negative. The lamp is off. It is just a shape." if not lamp and not doneB; add radio "TOWER: Hold, Brenda. The lamp is taken." if lamp and cleared != "" and cleared != "B" and not doneB; do goB if lamp and cleared == "" and not doneB
do goB : cleared = "B"; swap scope "B" "b"; add radio "TOWER: Brenda, cleared to bonk. Lamp, runway 40W."
do holdB : add radio "BRENDA: Holding. Reluctantly. Around what, though." if cleared == "B"; swap scope "b" "B"; cleared = "" if cleared == "B"
do landB : swap scope "b" ","; doneB = 1; landed = landed + 1; cleared = ""; add radio "BRENDA: Landed. I am never leaving."; say "All four moths are on one lamp. The lamp is now mostly moth. Good night." if landed == 4
do bumpB : bumps = bumps + 1; add radio "PANIC: Brenda has bumped the lamp without clearance."
tile C bright white "D" wander 0.8 : do bumpC if lamp
tile c black on yellow "D" chase 0.6 : do landC
do clearC : add radio "TOWER: Negative, Dusty. You are already on it." if doneC; add radio "TOWER: Negative. The lamp is off. It is just a shape." if not lamp and not doneC; add radio "TOWER: Hold, Dusty. The lamp is taken." if lamp and cleared != "" and cleared != "C" and not doneC; do goC if lamp and cleared == "" and not doneC
do goC : cleared = "C"; swap scope "C" "c"; add radio "TOWER: Dusty, cleared to bonk. Lamp, runway 40W."
do holdC : add radio "DUSTY: Holding. Reluctantly. Around what, though." if cleared == "C"; swap scope "c" "C"; cleared = "" if cleared == "C"
do landC : swap scope "c" ","; doneC = 1; landed = landed + 1; cleared = ""; add radio "DUSTY: Landed. I am never leaving."; say "All four moths are on one lamp. The lamp is now mostly moth. Good night." if landed == 4
do bumpC : bumps = bumps + 1; add radio "PANIC: Dusty has bumped the lamp without clearance."
tile D bright white "K" wander 0.8 : do bumpD if lamp
tile d black on yellow "K" chase 0.6 : do landD
do clearD : add radio "TOWER: Negative, Keith. You are already on it." if doneD; add radio "TOWER: Negative. The lamp is off. It is just a shape." if not lamp and not doneD; add radio "TOWER: Hold, Keith. The lamp is taken." if lamp and cleared != "" and cleared != "D" and not doneD; do goD if lamp and cleared == "" and not doneD
do goD : cleared = "D"; swap scope "D" "d"; add radio "TOWER: Keith, cleared to bonk. Lamp, runway 40W."
do holdD : add radio "KEITH: Holding. Reluctantly. Around what, though." if cleared)~~~"
     R"~~~( == "D"; swap scope "d" "D"; cleared = "" if cleared == "D"
do landD : swap scope "d" ","; doneD = 1; landed = landed + 1; cleared = ""; add radio "KEITH: Landed. I am never leaving."; say "All four moths are on one lamp. The lamp is now mostly moth. Good night." if landed == 4
do bumpD : bumps = bumps + 1; add radio "PANIC: Keith has bumped the lamp without clearance."
do flick : lamp = 1 - lamp; add radio "TOWER: Lamp on. Resume wanting it." if lamp; do dark if not lamp
do dark : swap scope "a" "A"; swap scope "b" "B"; swap scope "c" "C"; swap scope "d" "D"; cleared = ""; add radio "TOWER: Lamp off. All moths, please forget what you were doing."
)~~~"},
    {"museum-of-buttons",
     R"~~~(app museum-of-buttons
about Six historic buttons under glass. You are asked, warmly, not to press any.
size 104
colours bright white on red
let dark = 0
let done = 0
let guard = "Welcome. Please keep your hands to yourself. Thank you."
let p1 = 0
let p2 = 0
let p3 = 0
let p4 = 0
let p5 = 0
let p6 = 0
ground {if(dark, "black", "red")}
colour {if(dark, "grey on black", "black on bright yellow")}
head ♦ THE NATIONAL MUSEUM OF BUTTONS ♦   please do not press the exhibits   ♦ incidents today: {done} ♦
colour
row
colour {if(dark, "dark grey on black", "black on grey")}
box No. 1
centre THE BIG RED ONE
if p1 == 0
colour {if(dark, "dark grey on black", "bright red on grey")}
art centre
     ▄▄████████▄▄
   ▄██████████████▄
   ▀██████████████▀
  ▐▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▌
  ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
else
colour {if(dark, "dark grey on black", "bright red on grey")}
art centre
 
      ▄▄▄▄▄▄▄▄
   ▄██████████████▄
  ▐▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▌
  ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 1 != 6, "(  muted  . . . . . . )", "Geneva, 1961. Purpose lost with the man.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p1, "You did this", "Do not press")} #1 : do b1
end
colour {if(dark, "dark grey on black", "black on grey")}
box No. 2
centre A STRANGER'S DOORBELL
if p2 == 0
colour {if(dark, "dark grey on black", "brown on grey")}
art centre
      ┌────────┐
      │  ▄██▄  │
      │  ▀██▀  │
      │  PUSH  │
      └────────┘
end
else
colour {if(dark, "dark grey on black", "brown on grey")}
art centre
    ╔═══════════╗
    ║ ▓▓  ▄▄    ║
    ║ ▓▓ (o o)  ║  YES?
    ║ ▓▓ /|_|\  ║
    ╚═══════════╝
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 2 != 6, "(  muted  . . . . . . )", "Brass. Leeds, 1974. Still connected.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p2, "You did this", "Do not press")} #2 : do b2
end
colour {if(dark, "dark grey on black", "black on grey")}
box No. 3
centre DO NOT PRESS
if p3 == 0
colour {if(dark, "dark grey on black", "blue on grey")}
art centre
    ┌──────────────┐
    │ DO NOT PRESS │
    └──────┬───────┘
         ▄███▄
        ▀▀▀▀▀▀▀
end
else
colour {if(dark, "dark grey on black", "blue on grey")}
art centre
    ┌──────────────┐
    │  NOT  AGAIN  │
    └──────┬───────┘
   ▄█▄ ▄███▄ ▄█▄ ▄█▄
   ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 3 != 6, "(  muted  . . . . . . )", "The one with the sign. Do not.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p3, "You did this", "Do not press")} #3 : do b3
end
end
row
colour {if(dark, "dark grey on black", "black on grey")}
box No. 4
centre LIFT, FLOOR 13
if p4 == 0
colour {if(dark, "dark grey on black", "magenta on grey")}
art centre
        ▄▄████▄▄
       ██      ██
       ██  13  ██
       ██      ██
        ▀▀████▀▀
end
else
colour {if(dark, "dark grey on black", "magenta on grey")}
art centre
    ┌──────┬──────┐
    │      │      │
    │  ▲ GOING ▲  │
    │      │      │
    └──────┴──────┘
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 4 != 6, "(  muted  . . . . . . )", "From a building with twelve floors.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p4, "You did this", "Do not press")} #4 : do b4
end
colour {if(dark, "dark grey on black", "black on grey")}
box No. 5
centre THE SNOOZE
if p5 == 0
colour {if(dark, "dark grey on black", "black on grey")}
art centre
 
     ▄▄▄▄▄▄▄▄▄▄▄▄▄▄
    █    SNOOZE    █
   ▄▀▀▀▀▀▀▀▀▀▀▀▀▀▀▄
   █    07:00     █
end
else
colour {if(dark, "dark grey on black", "black on grey")}
art centre
            z Z
        z Z
     ▄▄▄▄▄▄▄▄▄▄▄▄▄▄
   ▄▀    (-_-)     ▀▄
   █    07:09     █
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 5 != 6, "(  muted  . . . . . . )", "Worn pale by one thumb, 1998 to 2023.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p5, "You did this", "Do not press")} #5 : do b5
end
colour {if(dark, "dark grey on black", "black on grey")}
box No. 6
centre MUTE
if p6 == 0
colour {if(dark, "dark grey on black", "green on grey")}
art centre
         ▄█
     ▄▄▄███  ) )
     ██████  ) ) )
     ▀▀▀███  ) )
         ▀█
end
else
colour {if(dark, "dark grey on black", "green on grey")}
art centre
         ▄█
     ▄▄▄███   \ /
     ██████    X
     ▀▀▀███   / \
         ▀█
end
end
colour {if(dark, "dark grey on black", "black on brown")}
text {if(p6 == 1 and 6 != 6, "(  muted  . . . . . . )", "Recovered from a conference call.")}
colour {if(dark, "dark grey on black", "bright white on red")}
button {if(p6, "You did this", "Do not press")} #6 : do b6
end
end
colour {if(dark, "bright yellow on black", "bright white on blue")}
box THE ATTENDANT (Mrs. Dunmore, 31 years)
text {guard}
end
colour {if(dark, "grey on black", "black on bright yellow")}
foot Keys 1-6 also do not press.  ·  Gift shop: replica buttons, glued.  ·  e: leave
do b1 : do again if p1 == 1; do first1 if p1 == 0
do first1 : p1 = 1; done = done + 1; guard = "The lights. All of them. Possibly Geneva's."; dark = 1; after 5 dark = 0; after 6 do shut if done == 6
key 1 : do b1
do b2 : do again if p2 == 1; do first2 if p2 == 0
do first2 : p2 = 1; done = done + 1; guard = "Somebody in Leeds has put their dressing gown on."; ring; after 6 do shut if done == 6
key 2 : do b2
do b3 : do again if p3 == 1; do first3 if p3 == 0
do first3 : p3 = 1; done = done + 1; guard = "It has had babies. They are also not to be pressed."; after 6 do shut if done == 6
key 3 : do b3
do b4 : do again if p4 == 1; do first4 if p4 == 0
do first4 : p4 = 1; done = done + 1; guard = "The building now has thirteen floors. We are the basement."; after 6 do shut if done == 6
key 4 : do b4
do b5 : do again if p5 == 1; do first5 if p5 == 0
do first5 : p5 = 1; done = done + 1; guard = "Nine more minutes, for everyone, whether wanted or not."; after 6 do shut if done == 6
key 5 : do b5
do b6 : do again if p6 == 1; do first6 if p6 == 0
do first6 : p6 = 1; done = done + 1; guard = "The placards have been muted. You are still on the call."; after 6 do shut if done == 6
key 6 : do b6
list sighs = "Again. You pressed it again.", "Mrs. Dunmore has written your shoes down.", "It is already pressed. That is the whole problem.", "I had a bad knee before you came in."
do again : guard = pick(sighs)
let shut = 0
do shut : shut = 1
key e : say "Mrs. Dunmore holds the door. She does not say goodbye."
if shut
at centre 58
colour bright yellow on black
box MUSEUM CLOSED
big BANNED
gap
centre All six. In one visit. Nobody has ever.
centre Your photograph has been hung in Room 7,
centre beneath a button, so that people press you.
gap
colour black on bright yellow
button Come back in a false moustache : restart
end
colour
end
)~~~"},
    {"night-exchange",
     R"~~~(app The night exchange
about Calls from things that cannot talk. Choose a call, then who should take it.
size 80
colours amber
let who = 1
let live = 0
let rings = 0
list calls = "THE MOON | I have been full for two nights and nobody has said anything. | you were BEAUTIFUL. we went shy. | You were 98.6 percent. We did not like to say. | i thought you were the lid of a tin.", "A TUESDAY | Do people look past me, or is it me? | somebody fell in love on you once. they never said which one. | You are one seventh of everything that ever happened. | i thought you were thursday.", "THE SOUP | I am going cold and I don't want to make a fuss. | MAKE A FUSS. steam a little. | You have eleven minutes. I am bringing a spoon. | what kind.", "THE GAP UNDER THE DOOR | They all ask who is at the door. Nobody asks me. | what's it like, being where the light gets in? | Nine millimetres. I have always respected it. | we speak every night.", "LAST YEAR | Did I leave anything behind? | yes. we're wearing it. | One glove, four photographs, a habit of looking up. | you can't come back in. i don't make the rules. i do.", "ONE SOCK | Has the other one called? | not yet. i'll stay on the line with you. | It is on line two, asking the same. Connecting you. | it's under me."
let list talk
calc c = at(calls)
calc from = 6 + (c - 1) * 13
calc to = 11 + (who - 1) * 26
calc lo = min(from, to)
calc hi = max(from, to)
head ☎  THE NIGHT EXCHANGE   ·   calls from things that cannot talk   ·   {clock()}
box THE BOARD
art
    {if(c == 1, "◉", "○")}            {if(c == 2, "◉", "○")}            {if(c == 3, "◉", "○")}            {if(c == 4, "◉", "○")}            {if(c == 5, "◉", "○")}            {if(c == 6, "◉", "○")}
   moon       tuesday       soup        the gap     last year       sock
end
colour {if(live, "bright yellow on black", "dark grey on black")}
art
{repeat(" ", from - 2)}{if(from == to, "┃", "┃")}
{repeat(" ", lo - 2)}{if(from < to, "┗", if(from > to, "┏", "┃"))}{repeat("━", max(0, hi - lo - 1))}{if(from < to, "┓", if(from > to, "┛", ""))}
{repeat(" ", to - 2)}┃
end
colour
art
         {if(who == 1 and live, "◉", "○")}                         {if(who == 2 and live, "◉", "○")}                         {if(who == 3 and live, "◉", "○")}
        WIB                       WOB                    SCRAMBLE
end
end
row 30 *
box WAITING
show calls 6 : live = 0
gap
button Wib : who = 1; do through
button Wob : who = 2; do through
button Scramble : who = 3; do through
end
box ON THE LINE
tint WIB: bright magenta
tint WOB: bright yellow
tint SCRAMBLE: bright cyan
feed talk 11
end
end
foot up, down: a call  ·  1 Wib  ·  2 Wob  ·  3 Scramble  ·  {plural(rings, "call")} taken
do through : live = 1; rings = rings + 1; add talk cell(calls, c, 1) + ": " + cell(calls, c, 2); after 1.4 do answer
do answer : add talk "  " + if(who == 1, "WIB: ", if(who == 2, "WOB: ", "SCRAMBLE: ")) + cell(calls, c, who + 2)
key 1 : who = 1; do through
key 2 : who = 2; do through
key 3 : who = 3; do through
)~~~"},
    {"one-small-comma",
     R"~~~(app One small comma
from visitor
about Push a comma into a sentence and save somebody. Three rooms.
size 80
colours white on black
let room = 1
let moves = 0
calc in1 = on(eat, ",", "_")
calc in2 = on(cats, ",", "_")
calc in3 = on(says, ",", "_")
calc done = if(room == 1, in1, if(room == 2, in2, if(room == 3, in3 == 2, 0)))
colour black on yellow
head ONE SMALL COMMA  ·  room {min(room, 3)} of 3  ·  {plural(moves, "step")}
colour
if room == 1
row 24 * 24
colour {if(done, "bright magenta", "bright magenta")}
art centre
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    {if(done, "o", "▽")}    │
└────┬────┘
 {if(done, "    │    ", "╙╨╜ │    ")}
 {if(done, "   ╱│╲   ", " ║ ╱│╲   ")}
end
colour white
box
gap
colour bright cyan
centre {if(done, "LET'S EAT, WOB", "LET'S EAT WOB")}
colour white
gap
if done
centre Wib: i only meant lunch.
gap
centre Wob: Punctuation. The lightest armour there is.
else
centre Wib: i'm just reading what it says.
gap
centre Wob: There is a comma missing and I would like it back.
end
end
colour yellow
art centre
┌─┐     ┌─┐
│{if(done, "○", "◉")}│     │{if(done, "◕", "◉")}│
│ └─────┘ │
│    {if(done, "‿", "□")}    │
└────┬────┘
     │     
    ╱│╲    
end
end
colour
map eat
##############################################################
#.........................#..................................#
#...@.....................#..................................#
#.........................#...............,..................#
#............................................................#
#..............oooooooooooooooooooooo_ooooooooo..............#
#............................................................#
##############################################################
end
sign eat 18 6 L E T ' S
sign eat 31 6 E A T
sign eat 41 6 W O B
end
if room == 2
row 24 * 24
colour bright green
art centre
┌───────┐
│       │
│ {if(done, "     ", "N O  ")} │
│ {if(done, "     ", "CATS ")} │
│      {if(done, "/", "•")}│
│       │
└───────┘
end
colour white
box
gap
colour bright cyan
centre {if(done, "NO, CATS PLEASE", "NO CATS PLEASE")}
colour white
gap
if done
centre Wob: Eleven have come in. I counted the tails.
gap
centre Scramble: this is what the sign always said.
else
centre Wib: she's been out there since tuesday.
gap
centre Scramble: i can read. i am waiting for better writing.
end
end
colour grey
art centre
 /\_/\  {if(done, "/\_/\ ", "     ")}
( {if(done, "^.^", "-.-")} ){if(done, "( o.o )", "       ")}
 > {if(done, "~", "^")} < {if(done, " > ^ <", "      ")}
{if(done, " /\_/\  /\_/\ ", "             ")}
{if(done, "( o.o )( -.- )", "              ")}
{if(done, " > ^ <  > ^ <", "             ")}
end
end
colour
map cats
##############################################################
#............................................................#
#...@.................................#......................#
#..........................,..........#......................#
#............................................................#
#.............ooooooo_oooooooooooooooooooooooooo.............#
#............................................................#
##############################################################
end
sign cats 17 6 N O
sign cats 25 6 C A T S
sign cats 36 6 P L E A S E
end
if room == 3
row 24 * 24
colour bright magenta
art centre
╭─┐     ╭─┐
│{if(done, "◉", "◕")}│     │{if(done, "◉", "○")}│
│ └─────┘ │
│    {if(done, "□", "‿")}    │
└────┬────┘
     │     
    ╱│╲    
end
colour white
box
gap
colour bright cyan
centre {if(in3 == 2, "WIB, SAYS WOB, IS WRONG", if(in3 == 1, "WIB SAYS WOB IS, WRONG?", "WIB SAYS WOB IS WRONG"))}
colour white
gap
if done
centre Wob: I do say that.
gap
centre Wib: put them BACK.
else
centre Wib: i do say that.
gap
centre Wob: Two commas and this is a different evening.
end
end
colour yellow
art centre
┌─┐     ┌─┐
│{if(done, "◠", "○")}│     │{if(done, "◠", "◕")}│
│ └─────┘ │
│    {if(done, "‿", "─")}    │
└────┬────┘
     │     
    ╱│╲    
end
end
colour
map says
##############################################################
#.............................#..............................#
#...@.........................#..............................#
#...................,............,...........................#
#............................................................#
#....ooooooooo_oooooooooooooooooooo_oooooooooooooooooooo.....#
#............................................................#
##############################################################
end
sign says 8 6 W I B
sign says 18 6 S A Y S
sign says 29 6 W O B
sign says 39 6 I S
sign says 46 6 W R O N G
end
if room > 3
gap
colour bright cyan
centre EATS, SHOOTS, AND IS HOME BY SIX.
colour
gap
art centre
╭─┐     ╭─┐    ┌─┐     ┌─┐
│◕│     │○│    │○│     │◕│
│ └─────┘ │    │ └─────┘ │
│    ▽    │ ,  │    ‿    │
└────┬────┘    └────┬────┘
end
gap
centre The comma lives with us now. It has a small bowl.
end
gap
if room > 3
row * 20 *
text
button Again : restart
text
end
else
row * 26 22 *
text
if done
colour black on bright green
button Next room : do next
colour
else
text Push the , into the gap
end
button Put it back : do again
text
end
end
foot arrows walk · walk into the , to push it · r puts it back · Enter: next
tile # dark grey on black "▒"
tile . dark grey on black "·"
tile o black on bright cyan solid " "
tile _ bright yellow on red "▼" any
tile , black on bright yellow push ","
tile @ black on white "☻"
key r : do again
key enter : do next if done
key right : walk right; moves = moves + 1
key left : walk left; moves = moves + 1
key up : walk up; moves = moves + 1
key down : walk down; moves = moves + 1
do again : reset eat if room == 1; reset cats if room == 2; reset says if room == 3
do next : room = room + 1
)~~~"},
    {"opinionated-lift",
     R"~~~(app opinionated-lift
about The Lift, with Wib and Wob in it.
size 56
colours white on black
let f = 1
let dest = 1
colour black on white
head THE LIFT
colour
colour black on cyan
box
row 13 7 *
button Roof : dest = 1
text {if(f == 1, "W&W", "")}
art
   *     .      *       .
      .      )      *
  _/\_____/\__[]______
end
end
end
colour
colour white on magenta
box
row 13 7 *
button Library : dest = 2
text {if(f == 2, "W&W", "")}
art
▌█▐▌▌█▐▐█▌▌▐█▌▐▌█▐▌▌
▌█▐▌▌█▐▐█▌▌▐█▌▐▌█▐▌▌
▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
end
end
colour
colour black on brown
box
row 13 7 *
button Kitchen : dest = 3
text {if(f == 3, "W&W", "")}
art
   ( (        ¤   ¤
  |===|__    (soup)
──┴───┴──────────────
end
end
end
colour
colour white on blue
box
row 13 7 *
button Moat : dest = 4
text {if(f == 4, "W&W", "")}
art
  ~      ~        ~
~~≈≈~~~≈≈~~><>~≈≈~~~
≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
end
end
end
colour
every 1 : f = f + if(f < dest, 1, if(f > dest, -1, 0))
colour black on white
foot {if(f == 4, "Wob: this floor is mostly water", "Press a floor")}
)~~~"},
    {"recipe-for-weather",
     R"~~~(app recipe-for-weather
about Recipe cards for making weather at home
size 90
colours white on red
ground ░ red on bright red
list pinned = "Do not make snow indoors again."
let done = ""
let cooking = 0
let heat = 0
let got = 0
let serve = "A window box"
let d0 = 0
let d1 = 0
let d2 = 0
let d3 = 0
let f0 = 0
let f1 = 0
let f2 = 0
let f3 = 0
let g0 = 0
let g1 = 0
let g2 = 0
let g3 = 0
let r0 = 0
let r1 = 0
let r2 = 0
let r3 = 0
calc have = if(dish == "Drizzle", d0+d1+d2+d3, if(dish == "Fog", f0+f1+f2+f3, if(dish == "Gale", g0+g1+g2+g3, r0+r1+r2+r3)))
colour black on bright yellow
head ☼  MRS. BAROMETER'S BOX OF HOME WEATHER  ☼   card no. {if(dish == "Drizzle", 7, if(dish == "Fog", 12, if(dish == "Gale", 23, 31)))}
colour black on white
tabs dish "Drizzle", "Fog", "Gale", "Rainbow"
colour
row 46 *
colour black on white
box {upper(dish)} (FROM SCRATCH)
if dish == "Drizzle"
colour red on white
text PREP 4 min · COOKS all afternoon · 1 garden
colour black on white
line
text You will need:
check d0 1 cup of sky, lukewarm
check d1 1 colander, held shoulder-high
check d2 1 Tuesday, unremarkable
check d3 Washing, freshly hung out
gap
text Pour the sky through the colander onto the Tuesday. Do not stir. The washing does the rest.
end
if dish == "Fog"
colour red on white
text PREP 10 min · COOKS till you lose the shed · 1 valley
colour black on white
line
text You will need:
check f0 2 kettles, boiled then ignored
check f1 1 bath towel of cloud
check f2 1 foghorn (or an uncle)
check f3 All windows shut, then not
gap
text Boil both kettles at once. Fold the cloud in gently. Sound the uncle every two minutes.
end
if dish == "Gale"
colour red on white
text PREP 30 sec · COOKS immediately · next door
colour black on white
line
text You will need:
check g0 1 hair dryer, on HURRICANE
check g1 Front and back doors, both open
check g2 8 loose receipts
check g3 A hat you are fond of
gap
text Stand in the hall. Release the receipts. Aim the dryer at the hat. Say goodbye to the hat.
end
if dish == "Rainbow"
colour red on white
text PREP 5 min · COOKS while unobserved · 2 pointers
colour black on white
line
text You will need:
check r0 Garden hose, thumb on end
check r1 The sun, directly behind you
check r2 7 colours (no beige)
check r3 Nobody looking straight at it
gap
text Put the sun behind you. Thumb the hose. Count seven colours quickly, before it counts you.
end
gap
colour black on white
text Make enough for:
choice serve "A window box", "The whole street", "Belgium"
gap
colour white on red
button MAKE IT : do make
button Bin it : do bin
colour black on white
end
colour white on blue
box THE KITCHEN WINDOW
colour white on blue
if done == "" and cooking == 0
dye "☼" bright yellow
dye "^" green
dye "▓" bright red
art centre
▓▓▓ ╔═════════╤═════════╗ ▓▓▓
▓▓▓ ║         │    ☼    ║ ▓▓▓
▓▓▓ ║         │         ║ ▓▓▓
 ▓▓ ╟─────────┼─────────╢ ▓▓ 
  ▓ ║   ^     │         ║ ▓ 
  ▓ ║  ^^^    │    ^    ║ ▓ 
 ▓▓ ║ ^^^^^  ^│^  ^^^   ║ ▓▓ 
    ╚═════════╧═════════╝
    ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
centre Outside: nothing in particular.
end
if cooking > 0
gap
gap
centre Stirring the atmosphere...
gap
colour bright yellow on blue
meter heat of 100
colour white on blue
centre {if(heat < 40, "warming the sky", if(heat < 75, "do not open the door", "it can hear you"))}
gap
end
if done == "Drizzle" and cooking == 0
colour bright blue on blue
art centre
  .--.       .---.
 (    )__   (     )__
(___(_____) (___(_____)
 '  '  ' '   '  '  '
   '  '  '  '   '  '
 '   '   ' '  '    '
  _|__|__|__|__|__|_
  [shirt]  [sock]
end
colour white on blue
gap
text Drizzle. The washing is exactly as wet as before you washed it.
text Made for: {serve}.
end
if done == "Fog" and cooking == 0
colour white on dark grey
art centre
░░░░░▒▒▒▒░░░░░▒▒▒░░░░░
▒▒▒░░░░░░▒▒▒▒░░░░░▒▒▒▒
░░░░▒▒▒░░░░░░░▒▒▒▒░░░░
▒▒░░░░ (uncle?)  ░░▒▒▒
░░▒▒▒▒░░░░▒▒▒░░░░▒▒▒░░
▒▒▒▒░░░▒▒▒▒░░░░▒▒░░░░▒
░░░░▒▒▒▒░░░▒▒▒▒░░░▒▒▒▒
end
colour white on blue
gap
text Fog. The shed is gone. Possibly the uncle too. He is still sounding.
text Made for: {serve}.
end
if done == "Gale" and cooking == 0
colour bright white on cyan
art centre
  ≈≈≈≈≈≈≈>    .-"-.
     ≈≈≈≈≈≈> _|___|_  →
 ≈≈≈≈≈≈≈≈>
    ▯    ≈≈≈≈≈≈>   ▯
 ≈≈≈≈> ▯   ≈≈≈≈≈≈≈≈>
      \\\\   ▯
 _____//////_____////__
   \\\\      \\\\
end
colour white on blue
gap
text Gale. Your hat now lives in Norway. The receipts were not needed.
text Made for: {serve}.
end
if done == "Rainbow" and cooking == 0
colour black on bright cyan
dye "█" red
dye "▓" bright yellow
dye "▒" green
dye "░" blue
art centre
       ▄▄█████████▄▄
    ▄████▓▓▓▓▓▓▓▓▓████▄
  ▄██▓▓▓▓▒▒▒▒▒▒▒▒▒▓▓▓▓██▄
 ██▓▓▒▒▒▒░░░░░░░░░▒▒▒▒▓▓██
██▓▒▒░░░░         ░░░░▒▒▓██
██▓▒▒░░      o      ░░▒▒▓██
██▓▒▒░░     /|\     ░░▒▒▓██
^^^^^^^^^^^^^/^\^^^^^^^^^^^
end
colour white on blue
gap
text Rainbow. Gold not included. A small man says it is under review.
text Made for: {serve}.
end
if done == "Flop" and cooking == 0
art centre

        .-~~~-.
      .(  -_-  ).
     (___________)


end
text A grey suggestion. You had {got} of 4 ingredients. Weather is not a soup: nothing can be left out.
end
line
colour bright yellow on blue
text Fridge magnet:
colour white on blue
feed pinned 3
end
end
colour black on bright yellow
foot Tick what you have. Then MAKE IT. Never double a gale.
colour
do make : heat = 0; got = have; cooking = 1; done = ""
do bin : done = ""; cooking = 0; heat = 0; add pinned "Binned the " + lower(dish) + ". Bin is now damp."
every 0.3 if cooking : heat = heat + 10
when heat >= 100 : cooking = 0; done = if(got == 4, dish, "Flop"); add pinned date() + ": " + if(got == 4, "made " + lower(dish) + ". Neighbours informed.", "tried " + lower(dish) + ". Don't."); heat = 0
)~~~"},
    {"say-it-and-it-is",
     R"~~~(app Say it and it is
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
)~~~"},
    {"shy-ghosts",
     R"~~~(app Shy ghosts
about Five crumbs in a dark garden with two apologetic ghosts
size 44
colours grey on black
let crumbs = 0
head Crumbs {crumbs} of 5
map yard
########################################
#............#.........................#
#............#.....c...................#
#...@cc......#...............G.........#
#......................................#
#........#######......########.........#
#......................................#
#......................#.......c.......#
#................G.....#...............#
#........c.............#...............#
#......................................#
########################################
end
tile # green on black "▓"
tile . dark grey on black
tile c bright yellow "•" take : crumbs = crumbs + 1
tile G white "Ö" wander 0.6 : say "Sorry"
when see(yard, x(yard) + 1, y(yard)) == "G" or see(yard, x(yard) - 1, y(yard)) == "G" or see(yard, x(yard), y(yard) + 1) == "G" or see(yard, x(yard), y(yard) - 1) == "G" : say "Sorry"
foot Arrows walk
)~~~"},
    {"sleep-installer",
     R"~~~(app sleep-installer
about SLEEP 1.0 Setup. It takes ages. It has questions. Do not force it.
size 90
colours bright white on blue
let p = 0
let ask = 0
let next = 1
let sx = 0
let sheep = 0
let back = 0
let done = 0
let wake = 0
let note = "Press nothing. Setup prefers it."
list files = "EYELIDS.SYS", "YAWN.EXE", "DUVET.DLL", "MELATONIN.DAT", "SNORE.DRV", "PILLOW_COLD.OVL", "DREAM_TEETH.BAK", "WORRY.TSR (cannot remove)", "SOCKS.OFF", "HYPNIC_JERK.BAT"
colour black on cyan
head  SLEEP 1.0 SETUP   (C) 1991 Nodland Systems      sheep counted: {sheep}
colour bright white on black
art
        .             *            .                     *                  ▄▄███
   *            .                        .        *                 .     ▄███▀
                          .                                  .            ███▌      .
        .                                      *                          ▀███▄
end
art
 
 
end
colour bright green on green
dye "╫─" bright yellow
art
                                       ╫──╫──╫──╫
                                       ╫──╫──╫──╫
▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▀▀▀▀▀▀▀▀▀▀▀▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄
end
colour bright white
at {sx + 2} {if(abs(sx - 36) < 5, 2, if(abs(sx - 36) < 10, 3, 5))}
art
  ██████
████████████
████████  ██
 █    █
end
colour black on grey
row 26 *
box Components
colour black on grey
text [{if(next > 1, "√", " ")}] Pillow
text [{if(next > 2, "√", " ")}] Archive
text [{if(next > 3, "√", " ")}] Left Arm
text [{if(next > 4, "√", " ")}] One More
text [{if(next > 5, "√", " ")}] Check
text [{if(done, "√", " ")}] Unconsciousness
end
colour bright white on blue
if ask == 0 and done == 0
box Copying
text {if(back == 1 and p < 80, "Going back to fetch something you forgot...", "Copying " + item(files, floor(p / 7) % 10 + 1) + " to C:\HEAD")}
gap
colour bright yellow on dark grey
meter p of 100
colour bright white on blue
centre {floor(p)}%   ·   about {if(p < 40, "4 minutes", if(p < 70, "8 hours", if(p < 95, "3 more sheep", "any moment, forever")))} remaining
gap
text {note}
end
end
if ask == 1
colour black on bright yellow
box SETUP NEEDS YOU: PILLOW
colour black on bright yellow
text Which side of the pillow should be the cold side?
gap
colour bright white on red
button The other one : do a11
button Both : do a12
button This one, again : do a13
colour black on bright yellow
end
end
colour bright white on blue
do a11 : ask = 0; note = "Installing the other one. It is now this one."; next = 2
do a12 : ask = 0; note = "Thermodynamics has been notified."; next = 2
do a13 : ask = 0; note = "It was never cold. You imagined it."; next = 2
do q1 : ask = 1; ring
if ask == 2
colour black on bright yellow
box SETUP NEEDS YOU: ARCHIVE
colour black on bright yellow
text Would you like to review something you said in 2011?
gap
colour bright white on red
button Yes : do a21
button Yes, in detail : do a22
button Yes, with faces : do a23
colour black on bright yellow
end
end
colour bright white on blue
do a21 : ask = 0; note = "Playing it now. And again."; next = 3
do a22 : ask = 0; note = "Loading 14 alternative replies you could have made."; next = 3
do a23 : ask = 0; note = "Restoring everyone's expressions from backup."; next = 3
do q2 : ask = 2; ring
if ask == 3
colour black on bright yellow
box SETUP NEEDS YOU: LEFT ARM
colour black on bright yellow
text Where shall we put your left arm?
gap
colour bright white on red
button Under you : do a31
button Over you : do a32
button In the drawer : do a33
colour black on bright yellow
end
end
colour bright white on blue
do a31 : ask = 0; note = "It will be dead by 03:00."; next = 4
do a32 : ask = 0; note = "It will wander off by 03:00."; next = 4
do a33 : ask = 0; note = "Sensible. Label it."; next = 4
do q3 : ask = 3; ring
if ask == 4
colour black on bright yellow
box SETUP NEEDS YOU: ONE MORE
colour black on bright yellow
text Install one more episode first?
gap
colour bright white on red
button No : do a41
button No (lying) : do a42
button It's only 58 min : do a43
colour black on bright yellow
end
end
colour bright white on blue
do a41 : ask = 0; note = "Honesty not detected. Installing anyway."; next = 5
do a42 : ask = 0; note = "Thank you for your candour. Installing two."; next = 5
do a43 : ask = 0; note = "It is 58 minutes and a cliffhanger."; next = 5
do q4 : ask = 4; ring
if ask == 5
colour black on bright yellow
box SETUP NEEDS YOU: CHECK
colour black on bright yellow
text Are you asleep yet?
gap
colour bright white on red
button Yes : do a51
button No : do a52
button Shh : do a53
colour black on bright yellow
end
end
colour bright white on blue
do a51 : ask = 0; note = "Liar. Sleepers cannot click. Rolling back."; p = 68; next = 5; back = 1
do a52 : ask = 0; note = "Good. Keep not trying. Trying voids the warranty."; next = 6
do a53 : ask = 0; note = "SHH accepted. Lowering the hum of the fridge."; next = 6
do q5 : ask = 5; ring
end
colour black on cyan
foot {if(ask, "Setup is waiting. The sheep is waiting.", "F3=Exit (greyed out)   F1=Lie still   F8=Flip pillow")}
colour
if done
at centre 60
colour bright white on black
box
colour bright blue on black
big Z Z Z
colour grey on black
gap
centre SLEEP has been installed successfully.
centre You must restart your body for changes to take effect.
gap
if wake == 1
colour bright yellow on black
big 07:00
centre Your free trial of sleep has expired.
colour grey on black
end
colour black on grey
button Install it again : restart
end
colour
end
every 0.12 : sx = sx + 2; do hop if sx > 74
do hop : sx = 0; sheep = sheep + 1
every 0.25 if ask == 0 and done == 0 : p = min(100, p + 1); do check
do check : do q1 if next == 1 and p >= 12; do q2 if next == 2 and p >= 31; do q3 if next == 3 and p >= 53; do q4 if next == 4 and p >= 74; do q5 if next == 5 and p >= 90; do fin if p >= 100
do fin : done = 1
when done : after 6 wake = 1; after 6 ring
key f1 : note = "Excellent lying. Very flat."
key f3 : note = "Exit is greyed out. You are in this now."
key f8 : note = "Pillow flipped. Cool side engaged for nine seconds."
)~~~"},
    {"sock-ledger",
     R"~~~(app Sock ledger
about A sock stock ledger like an old spreadsheet
size 60
colours grey on blue
list socks = "Stripy | 3 | 2", "Grey | 1 | 1", "Walking | 0 | 4"
let had = 0
menu File
item Burn everything : clear socks
end
menu Sort
item By name : had = count(socks); clear socks; add socks "Grey | 1 | 1" if had > 0; add socks "Stripy | 3 | 2" if had > 0; add socks "Walking | 0 | 4" if had > 0
item Stripy first : had = count(socks); clear socks; add socks "Stripy | 3 | 2" if had > 0; add socks "Grey | 1 | 1" if had > 0; add socks "Walking | 0 | 4" if had > 0
end
head SOCKS.WK1
box A1: SOCK STOCK
table socks 6 Sock, Left, Right
line
text Odd socks: {total(socks, abs(c2 - c3))}
end
foot READY
)~~~"},
    {"swamp-bank",
     R"~~~(app swamp-bank
about BOGNET 1989, online banking for people who live in a swamp
size 80
colours yellow on green
let in = 0
let pin = ""
list accts = "Current (damp) | 212", "Savings (wet) | 1400", "Toad Bond | 60"
list log = "Welcome. Please wipe your feet.", "23/11 Heron withdrew 40. Was not a customer."
let amt = "10"
let a = 0
let b = 0
let half = 0
let sunk = 0
menu Account
item Log off : in = 0; clear pin
item Close account : say "To close an account, visit the branch. The branch sank in March."
end
menu Help
item What is a gulp : say "The swamp's currency. One gulp = one fly, or two smaller flies who agree."
item Speak to a person : say "Deborah is a newt. Deborah will be with you after winter."
end
colour black on bright green
head ▓▒░ BOGNET '89 ░▒▓  FIRST SWAMP MUTUAL  ░ 1200 BAUD ░
colour
if in == 0
gap
dye "█▀▄" bright yellow
art centre
▄▀▀▀▀ █     █ ▄▀▀▀▄ █▄   ▄█ █▀▀▀▄    █▀▀▀▄ ▄▀▀▀▄ █▄    █ █   ▄▀
▀▄▄▄  █     █ █▄▄▄█ █ ▀▄▀ █ █▄▄▄▀    █▄▄▄▀ █▄▄▄█ █ ▀▄  █ █▄▄▀
    █ █ ▄█▄ █ █   █ █  ▀  █ █        █   █ █   █ █   ▀▄█ █  ▀▄
▀▀▀▀   ▀   ▀  ▀   ▀ ▀     ▀ ▀        ▀▀▀▀  ▀   ▀ ▀     ▀ ▀    ▀
end
gap
dye "@" bright yellow
dye "()_<>^" bright green
dye "~" bright cyan
dye "|#\/" brown
art centre
       | |                  @..@                  | |
       |#|                 (----)                 |#|
   \|  |#|  |/            ( >__< )            \|  |#|  |/
    \| |#| |/             ^^ ~~ ^^             \| | | |/
 ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
end
gap
centre Your PIN is four of anything. Frogs: count legs.
row 24 32 *
text
box 1200 BAUD MODEM
field pin PIN : do dial
button DIAL IN : do dial
end
text
end
gap
else
gap
row 44 *
box YOUR HOLDINGS (GULPS)
table accts 4 Account, Gulps
line
colour bright yellow
text NET WORTH: {sum(accts, 2)} gulps
colour bright green
text Swallowed by the bog so far: {sunk}
colour
meter sunk of 100
end
box TELLER
text Pick an account at left.
field amt Gulps
colour black on bright green
button PAY IN : put accts, at(accts), 2, cell(accts, at(accts), 2) + abs(floor(amt)); add log "26/12/89 Paid in " + abs(floor(amt)) + " to " + cell(accts, at(accts), 1) + ". Still damp."
button TAKE OUT : do take
colour white on brown
button DREDGE : do dredge
colour bright green on green
art
      _.-~~~-._     .--.
 ~~~~(_o_____o_)~~~~\__/~~~~~~
end
colour
end
end
box STATEMENT
tint BOG black on bright green
tint NO: white on red
feed log 5
end
end
colour black on bright green
ticker ★ RATES: Savings -2% (it sinks) ★ NEW: Lily-pad mortgages, subject to frog ★ Do NOT bank by eel ★ Our vault is 4 feet down and getting lower ★
foot F1 help   Interest is paid to the bog, not by it
colour
do dial : in = 1 if len(pin) == 4; say "Four. A heron could manage four." if len(pin) != 4
do take : a = abs(floor(amt)); b = cell(accts, at(accts), 2); add log "NO: " + cell(accts, at(accts), 1) + " has " + b + ". You asked for " + a + "." if b < a; add log "26/12/89 Took " + a + " gulps. Handed over wet." if b >= a; put accts, at(accts), 2, b - a if b >= a
do dredge : half = floor(sunk / 2); add log "NO: nothing to dredge. Only a boot." if sunk == 0; add log "Dredged up " + half + ". The other half is a turtle's now." if sunk > 0; put accts, 1, 2, cell(accts, 1, 2) + half if sunk > 0; sunk = 0
every 6 if in and cell(accts, 1, 2) > 0 : put accts, 1, 2, cell(accts, 1, 2) - 1; sunk = sunk + 1; add log "BOG TAX: 1 gulp has gone under."
key f1 : say "Choose an account, type Gulps, then PAY IN or TAKE OUT. DREDGE gets half of what sank."
)~~~"},
    {"tea-reactor",
     R"~~~(app tea-reactor
about The control room of a nuclear tea station. Brew a cup the staff will accept. Do not let the tea go critical.
size 100
colours black on grey
let temp = 62
let tan = 8
let heat = 1
let bags = 1
let cups = 0
let morale = 3
let dead = 0
let why = ""
let tick = 0
let list temps = "40", "48", "55", "62"
let list log = "07:00  Shift begins. Somebody has already used your mug.", "07:00  A good cup is 80 to 100 degrees and 40 to 70 tannin."
list faults = "INTERN has turned the heat up to 3. 'It was slow.'", "DEREK from accounts has added a teabag 'for luck'.", "Cold draught in Sector B. Somebody left the door.", "A custard cream has fallen into the core."
tint revolt bright red
tint INTERN bright yellow
tint DEREK bright yellow
tint Accepted bright green
colour black on bright yellow
head ☼ SIZEWELL TEA ☼  Unit 1 Brewing Reactor  ·  shift {clock()}  ·  cups accepted: {cups}  ·  morale {repeat("♥", morale)}{repeat("·", 3 - morale)}
colour
row 38 * 26
colour white on black
box CORE (teapot)
colour grey on black
art
            _____▄▄_____
         ▄▀▀            ▀▀▄
end
colour bright yellow on black
art
        ║  {if(bags > 0, "┃", "╹")}    {if(bags > 1, "┃", "╹")}    {if(bags > 2, "┃", "╹")}    {if(bags > 3, "┃", "╹")}  ║
end
colour {if(tan < 30, "bright cyan on black", if(tan <= 70, "brown on black", "red on black"))}
art
  ▄▄    ║{if(temp > 99, "°∘▒°∘▒°▒▒∘°▒°∘▒°∘▒°∘", if(temp > 80, "▒▒∘▒▒▒▒°▒▒▒∘▒▒▒▒°▒▒", "▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀"))}║▀▀▀▄
   ▀▄   ║▒{if(bags > 0, "███", "▒▒▒")}▒▒{if(bags > 1, "███", "▒▒▒")}▒▒{if(bags > 2, "███", "▒▒▒")}▒▒{if(bags > 3, "███", "▒▒▒")}▒║   █
    ▀▄  ║▒{if(bags > 0, "███", "▒▒▒")}▒▒{if(bags > 1, "███", "▒▒▒")}▒▒{if(bags > 2, "███", "▒▒▒")}▒▒{if(bags > 3, "███", "▒▒▒")}▒║   █
     ▀▄▄║{if(temp > 99, "▒°∘▒°∘▒°∘▒▒°∘▒°∘▒°∘▒", if(temp > 80, "▒▒▒▒°▒▒▒▒∘▒▒▒▒°▒▒▒▒", "▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒"))}║▄▄▄▀
end
colour grey on black
art
        ╚════════════════════╝
end
colour {if(heat == 0, "dark grey on black", if(heat == 1, "bright blue on black", if(heat == 2, "bright yellow on black", "bright red on black")))}
art
         {if(heat == 0, "   element off      ", if(heat == 1, "▲     ▲     ▲     ▲ ", if(heat == 2, "▲▲▲ ▲▲▲ ▲▲▲ ▲▲▲ ▲▲", "▓▲▓▲▓▲▓▲▓▲▓▲▓▲▓▲▓▲▓▲")))}
end
end
colour black on grey
box INSTRUMENTS
text WATER  {round(temp)}°C   {if(temp < 80, "too cold", if(temp <= 100, "JUST RIGHT", "TOO HOT"))}
colour {if(temp < 80, "bright blue on dark grey", if(temp <= 100, "bright green on dark grey", "bright red on dark grey"))}
meter temp of 120
colour
gap
text TANNIN {round(tan)}%   {if(tan < 40, "weak", if(tan <= 70, "JUST RIGHT", "STEWING"))}
colour {if(tan < 40, "bright blue on dark grey", if(tan <= 70, "bright green on dark grey", "bright red on dark grey"))}
meter tan of 100
colour
gap
text Heat {heat}/3   Teabags in {bags}/4
gap
text TEMPERATURE, RECENT
colour bright green on black
chart temps 4
colour
end
colour white on black
box ALARMS
colour {if(temp >= 80 and temp <= 100 and tan >= 40 and tan <= 70, "black on bright green", "dark grey on black")}
centre ◘ POUR NOW ◘
gap
colour {if(temp > 100, "bright yellow on red", "dark grey on black")}
centre HIGH TEMP
gap
colour {if(tan > 70, "bright yellow on red", "dark grey on black")}
centre STEW HAZARD
gap
colour {if(temp < 60, "white on blue", "dark grey on black")}
centre TEPID
gap
colour {if(bags == 0, "black on bright yellow", "dark grey on black")}
centre NO TEA IN TEA
gap
colour {if(morale < 2, "bright yellow on magenta", "dark grey on black")}
centre STAFF UNREST
end
end
colour white on blue
button Heat − : heat = max(0, heat - 1)
button Heat + : heat = min(3, heat + 1)
button Bag in : bags = min(4, bags + 1)
button Bag out : bags = max(0, bags - 1)
button Milk coolant : do milk
colour black on bright green
button POUR : do pour
colour bright yellow on red
button SCRAM : do scram
colour white on black
box REACTOR LOG
feed log 4
end
colour black on bright yellow
foot h/H heat · b/B bags · m milk · p POUR · s SCRAM (drops a biscuit on everything)
colour
if dead
at centre 60
colour bright yellow on red
box ☢ INCIDENT ☢
colour bright yellow on red
art centre
      ▄▄▄███████▄▄▄
   ▄███▓▓▒▒░░▒▒▓▓███▄
    ▀▀██▓▓▓▓▓▓▓██▀▀
          ▐███▌
          ▐███▌
    ▄▄▄▄███████▄▄▄▄
end
gap
centre {why}
centre Cups accepted before the incident: {cups}
gap
colour black on bright yellow
button Mop up and start again : restart
colour bright yellow on red
end
colour
end
do milk : temp = max(20, temp - 14); tan = max(0, tan - 6); add log clock() + "  Milk injected. The core goes beige and calm."
do scram : heat = 0; bags = 0; temp = max(20, temp - 30); tan = max(0, tan - 25); add log clock() + "  SCRAM. A digestive has been dropped on the pile."
do bin : tan = 6; temp = max(20, temp - 20); bags = 1
do pour : do good if temp >= 80 and temp <= 100 and tan >= 40 and tan <= 70; do bad if not (temp >= 80 and temp <= 100 and tan >= 40 and tan <= 70)
do good : cups = cups + 1; morale = min(3, morale + 1); add log clock() + "  Accepted. 'Oh, lovely,' says Shift B."; do bin
do bad : morale = morale - 1; add log clock() + "  " + if(temp < 80, "Lukewarm cup. Open revolt in Turbine Hall.", if(temp > 100, "Cup is steam. Mug evacuated. Staff revolt.", if(tan < 40, "Hot milk with a rumour of tea. Staff revolt.", "You could tar a roof with that. Staff revolt."))); do bin; do quit if morale <= 0
do quit : dead = 1; why = "The staff have ordered COFFEE."
every 1 if dead == 0 : do physics
do physics : tick = tick + 1; temp = max(20, min(125, temp + heat * 4 - 4)); tan = max(0, min(100, tan + bags * max(0, temp - 55) / 14)); add temps round(temp); limit temps 22; do fault if tick % 13 == 0; do boom if temp >= 118; do stew if tan >= 100
do boom : dead = 1; why = "BOIL-OFF. The kettle has left the county."
do stew : dead = 1; why = "TANNIN CRITICAL. The spoon dissolved."
do fault : do f1 if tick % 52 == 13; do f2 if tick % 52 == 26; do f3 if tick % 52 == 39; do f4 if tick % 52 == 0
do f1 : heat = 3; add log clock() + "  " + item(faults, 1); ring
do f2 : bags = min(4, bags + 1); add log clock() + "  " + item(faults, 2); ring
do f3 : temp = max(20, temp - 18); add log clock() + "  " + item(faults, 3)
do f4 : tan = min(95, tan + 12); add log clock() + "  " + item(faults, 4)
key h : heat = max(0, heat - 1) if dead == 0
key H : heat = min(3, heat + 1) if dead == 0
key b : bags = min(4, bags + 1) if dead == 0
key B : bags = max(0, bags - 1) if dead == 0
key m : do milk if dead == 0
key p : do pour if dead == 0
key s : do scram if dead == 0
)~~~"},
    {"the-lift",
     R"~~~(app the-lift
about Five floors, one lift, one Wib.
size 34
colours bright cyan on blue
let f = 1
let dest = 1
let wait = 2
let moving = 0
colour black on bright magenta
head WIB TOWERS
colour
art
         _/\_
   ┌──────────────────┐
   │   {if(f == 5, "┌─◕‿◕─┐", if(f < 5, "   ╎   ", "       "))}   ☼    │
   │ 5 {if(f == 5, "│ Wib │", if(f < 5, "   ╎   ", "       "))}        │
   ╞═══{if(f == 5, "└─────┘", "═══════")}════════╡
   │   {if(f == 4, "┌─◕‿◕─┐", if(f < 4, "   ╎   ", "       "))}     ▄▟ │
   │ 4 {if(f == 4, "│ Wib │", if(f < 4, "   ╎   ", "       "))}   ▄▟██ │
   ╞═══{if(f == 4, "└─────┘", "═══════")}════════╡
   │   {if(f == 3, "┌─◕‿◕─┐", if(f < 3, "   ╎   ", "       "))}  ┌─┐   │
   │ 3 {if(f == 3, "│ Wib │", if(f < 3, "   ╎   ", "       "))}  └─┘   │
   ╞═══{if(f == 3, "└─────┘", "═══════")}════════╡
   │   {if(f == 2, "┌─◕‿◕─┐", if(f < 2, "   ╎   ", "       "))}   ♣    │
   │ 2 {if(f == 2, "│ Wib │", if(f < 2, "   ╎   ", "       "))}   ▀    │
   ╞═══{if(f == 2, "└─────┘", "═══════")}════════╡
   │   {if(f == 1, "┌─◕‿◕─┐", "       ")}  ╔═╗   │
   │ 1 {if(f == 1, "│ Wib │", "       ")}  ║•║   │
   ╧═══{if(f == 1, "└─────┘", "═══════")}════════╧
end
colour bright yellow
centre Floor {f}
if f == 4
centre This one is all stairs
end
colour black on cyan
button 1 : dest = 1; wait = 0
button 2 : dest = 2; wait = 0
button 3 : dest = 3; wait = 0
button 4 : dest = 4; wait = 0
button 5 : dest = 5; wait = 0
colour
every 1 : moving = wait == 0; f = f + 1 if moving and f < dest; f = f - 1 if moving and f > dest; wait = wait - 1 if wait > 0; dest = random(1, 5) if moving == 0 and wait == 0; wait = 3 if moving and f == dest
)~~~"},
    {"the-sea-by-two",
     R"~~~(app The sea by two
about A count of the waves that two people kept changing while it ran.
size 80
colours blues
let waves = 0
let phase = 0
let list w
let list h = "3"
every 1 : waves = waves + 1; do wave
every 0.2 : phase = phase + 1
do wave : top w "{waves} | {round(0.6 + abs(sin(waves * 1.7)) * 1.4, 1)} m | {item(moods, waves % 7 + 1)}"; add h 1 + round(abs(sin(waves * 1.7)) * 9); limit h 34; drop w 9 if count(w) > 8
list moods = "sulky", "showing off", "nearly", "for somebody else", "a repeat", "shy", "the good one"
colour black on bright yellow
head THE SEA, by two people who disagree
colour
row 26 *
box SO FAR
big {waves}
text waves since we sat down
end
colour bright cyan on black
box
dye "o▲" bright yellow
art
{repeat(" ", 18 + round(sin(phase / 9) * 9))}  ▲
{repeat(" ", 18 + round(sin(phase / 9) * 9))}o ▲▲ o
{repeat(" ", 17 + round(sin(phase / 9) * 9))}▀▀▀▀▀▀▀▀
{mid(repeat("~  ~~ ~ ", 9), phase % 8 + 1, 44)}
{mid(repeat("≈ ≈≈  ≈≈≈ ", 8), 10 - floor(phase / 2) % 10, 44)}
{mid(repeat("~~  ~ ~~~  ", 7), phase % 11 + 1, 44)}
end
end
end
colour
row * 34
box LEDGER
table w 8 Wave, Height, Mood
end
colour bright green on black
box HEIGHT
chart h 7
gap
text margin of error: one wave
end
end
colour black on bright yellow
foot Wob: Number {max(0, waves - waves % 7 - 1)} was the good one. I would not normally say.
)~~~"},
    {"two-heads-one-form",
     R"~~~(app two-heads-one-form
about Self Assessment for one body with two heads. Both write at once. You decide whose ink counts.
size 106
colours black on brown
let q = 1
let t = 0
let tax = 2000
let pa = 0
let ga = 0
let ps = "I have brought the slips."
let gs = "I have brought a flute."
let f1 = ""
let f2 = ""
let f3 = ""
let f4 = ""
let f5 = ""
let f6 = ""
for n = 1 to 6
let w$n = 0
end
part line n label a b
text $n. $label
if q == $n
colour bright white on magenta
text {pad(mid("$a", 1, t) + if(t < len("$a"), "█", ""), 52)}
colour black on bright green
text {pad(mid("$b", 1, t) + if(t < len("$b"), "█", ""), 52)}
colour black on white
end
if q > $n
colour {if(w$n == 1, "magenta on white", if(w$n == 2, "green on white", "red on white"))}
text    {f$n}
colour black on white
gap
end
if q < $n
colour grey on white
text    . . . . . . . . . . . . . . . . . . . . . . . . .
text    . . . . . . . . . . . . . . . . . . . . . . . . .
colour black on white
end
end
colour bright yellow on black
head FORM 2H(B)  ·  SELF ASSESSMENT FOR PERSONS SHARING ONE NECK AND ONE NATIONAL INSURANCE NUMBER
colour
row 24 * 24
colour bright white on magenta
box PRUDENCE (left)
if pa < 2
art centre
  ▄▄▄▄▄▄▄▄▄▄
 █▀▀▀▀▀▀▀▀▀▀█
 █ ┌─┐  ┌─┐ █
 █ │•├──┤•│ █
 █ └─┘  └─┘ █
 █    ▐     █
 █   ────   █
 ▀▄▄▄▄▄▄▄▄▄▄▀
     ████
end
else
colour bright white on red
art centre
  ▄▄▄▄▄▄▄▄▄▄
 █▀▀▀▀▀▀▀▀▀▀█
 █ ┌─┐  ┌─┐ █
 █ │ò├──┤ó│ █
 █ └─┘  └─┘ █
 █    ▐     █
 █   ╱▔▔╲   █
 ▀▄▄▄▄▄▄▄▄▄▄▀
     ████
end
colour bright white on magenta
end
gap
text "{ps}"
gap
text Temper
meter pa of 3
end
colour black on white
box HM REVENUE & CUSTOMS
use line 1 "FULL NAME OF TAXPAYER" "Prudence Margaret Vail" "Gus (just Gus) (the Great)"
use line 2 "OCCUPATION" "Actuary, grade II" "Harpist, resting since 2019"
use line 3 "INCOME THIS YEAR" "41,300.00 pounds. See slips." "Some soup. A man gave me a coat."
use line 4 "DEPENDANTS" "None whatsoever." "One moth, Alan. He is studying."
use line 5 "ALLOWABLE EXPENSES" "Stationery, 14.20" "The harp. Its cart. Its feelings."
use line 6 "DECLARATION" "True, complete and in black ink." "True in the way that songs are."
end
colour black on bright green
box GUS (right)
if ga < 2
art centre
   ≈≈≈≈≈≈≈≈
 ≈≈▄▄▄▄▄▄▄▄≈≈
 ≈█        █≈
 ≈█  ◕  ◕  █≈
 ≈█ ░    ░ █≈
 ≈█    ▌   █≈
  █  ╲▁▁╱  █
  ▀▄▄▄▄▄▄▄▄▀
     ████
end
else
colour black on bright red
art centre
   ≈≈≈≈≈≈≈≈
 ≈≈▄▄▄▄▄▄▄▄≈≈
 ≈█  ╲  ╱  █≈
 ≈█  ◉  ◉  █≈
 ≈█ ░    ░ █≈
 ≈█    ▌   █≈
  █  ╱▔▔╲  █
  ▀▄▄▄▄▄▄▄▄▀
     ████
end
colour black on bright green
end
gap
text "{gs}"
gap
text Temper
meter ga of 3
end
end
if q <= 6
row
colour bright white on magenta
button Ink PRUDENCE (p) : do left
colour black on bright green
button Ink GUS (g) : do right
colour bright yellow on red
button Let them fight (f) : do fight
end
end
colour bright white on black
foot Box {min(q, 6)} of 6  ·  tax due so far: £{tax}  ·  penalties apply to the whole body
colour
if q > 6
at centre 52
colour bright white on red
box ▓ ASSESSMENT ▓
colour bright white on red
centre TAX DUE, IN POUNDS
big {max(0, tax)}
gap
centre {if(tax > 2600, "PAYABLE BY BOTH HEADS. Prudence has already set up the standing order.", if(tax < 1400, "Very small. HMRC would like a word about the moth.", "A compromise. Neither head will speak to the other until April."))}
gap
centre Signed: {f1}
gap
colour black on white
button Amend the return : restart
end
colour
end
every 0.05 if q <= 6 and t < 40 : t = t + 1
do left : do lf if t > 8
do right : do rf if t > 8
do fight : do ff if t > 8
do lf : f1 = "Prudence Margaret Vail" if q == 1; w1 = 1 if q == 1; f2 = "Actuary, grade II" if q == 2; w2 = 1 if q == 2; f3 = "41,300.00 pounds. See slips." if q == 3; w3 = 1 if q == 3; f4 = "None whatsoever." if q == 4; w4 = 1 if q == 4; f5 = "Stationery, 14.20" if q == 5; w5 = 1 if q == 5; f6 = "True, complete and in black ink." if q == 6; w6 = 1 if q == 6; pa = max(0, pa - 1); ga = min(3, ga + 1); ps = pick(pyes); gs = pick(gno); tax = tax + item(pcost, q); do next
do rf : f1 = "Gus (just Gus) (the Great)" if q == 1; w1 = 2 if q == 1; f2 = "Harpist, resting since 2019" if q == 2; w2 = 2 if q == 2; f3 = "Some soup. A man gave me a coat." if q == 3; w3 = 2 if q == 3; f4 = "One moth, Alan. He is studying." if q == 4; w4 = 2 if q == 4; f5 = "The harp. Its cart. Its feelings." if q == 5; w5 = 2 if q == 5; f6 = "True in the way that songs are." if q == 6; w6 = 2 if q == 6; ga = max(0, ga - 1); pa = min(3, pa + 1); gs = pick(gyes); ps = pick(pno); tax = tax + item(gcost, q); do next
do ff : f1 = "~~~ torn, inky, illegible ~~~" if q == 1; w1 = 3 if q == 1; f2 = "~~~ torn, inky, illegible ~~~" if q == 2; w2 = 3 if q == 2; f3 = "~~~ torn, inky, illegible ~~~" if q == 3; w3 = 3 if q == 3; f4 = "~~~ torn, inky, illegible ~~~" if q == 4; w4 = 3 if q == 4; f5 = "~~~ torn, inky, illegible ~~~" if q == 5; w5 = 3 if q == 5; f6 = "~~~ torn, inky, illegible ~~~" if q == 6; w6 = 3 if q == 6; pa = 3; ga = 3; ps = "That was MY pen."; gs = "I bit the form."; tax = tax + 250; do next
list pyes = "Obviously.", "Thank you. Noted.", "I shall file that.", "Correct. As usual."
list pno = "That is not a number.", "They will audit us.", "I share a LIVER with this.", "Put it on record that I sighed."
list gyes = "ha HA.", "You get me.", "Alan will be thrilled.", "A triumph for song."
list gno = "You've killed it.", "So grey. So grey.", "I'm humming until April.", "Coward's ink."
list pcost = "0", "0", "900", "0", "-20", "0"
list gcost = "50", "-100", "-900", "-300", "-600", "400"
do next : q = q + 1; t = 0; ring if q == 7
key p : do left if q <= 6
key g : do right if q <= 6
key f : do fight if q <= 6
)~~~"},
    {"two-panes",
     R"~~~(app two-panes
about A file mover in the manner of 1990.
size full
colours cyan on blue
let list pantry = "jam.txt", "eel.doc", "hope.bak"
let list bin = "crumbs.txt"
menu File
item Move F6 : add bin chosen(pantry) if count(pantry) > 0; drop pantry if count(pantry) > 0
end
menu Help
item Keys : say "F6 moves the chosen file of PANTRY to BIN"
item About : say "Larder Commander 1.0 (1990). Eat at your own risk."
end
colour black on cyan
head ≡ LARDER COMMANDER ≡
colour
row
box PANTRY
show pantry 14
line
text {plural(count(pantry), "file")}
end
box BIN
show bin 14
line
text {plural(count(bin), "file")}
end
end
colour yellow
text C:\KITCHEN>_
colour black on cyan
foot F1 Help   F6 Move   ↑↓ Choose
colour
key f6 : add bin chosen(pantry) if count(pantry) > 0; drop pantry if count(pantry) > 0
key f1 : say "F6 moves the chosen file of PANTRY to BIN"
)~~~"},
    {"two-taps-and-a-plug",
     R"~~~(app Two taps and a plug
about One tap runs sea into the world, the other runs night. The plug lets both out.
size 80
can desk
colours blues
let sea = 10
let late = 13
let tapsea = 0
let tapnight = 0
let plug = 0
let said1 = 0
let said2 = 0
let said3 = 0
let said4 = 0
calc deep = round((sea - 1) / 21 * 100)
calc dark = round((late - 13) / 9 * 100)
start : run open_land title="the bath" x=0 y=0 w=80 h=33 text="length 9999|mode vga|seed 8|sky west=20 clouds=.2|hour 13|sea 10|grow flat 0 0 126 126 y=2 stuff=sand rough=.6|grow island 14 24 22 y=9 high=3 rough=.5|grow hill 14 26 15 high=13 rough=.2|put castle 14 26|put house 6 14|put tree 22 14|put tree 27 20|put pine 2 24|put lamp 10 12|write \"HELLO\" -4 -15 y=2 stuff=pink|raft boat boat 19 10 -6|being wib 17 -7|being wob 21 -7|ride wib boat -2 -2|ride wob boat 2 -2|captions bottom|camera 3 25 -52 look=3,12.5,4"; run move_window id=self x=0 y=33; run focus_window id=self
colour black on bright cyan
head TWO TAPS AND A PLUG  ·  please leave the world as you found it
colour
row 27 * 27
colour {if(tapsea, "bright cyan on blue", "grey on blue")}
box SEA
art centre
   ▄▄███▄▄
     ▐█▌
 ▄▄▄▄███▄▄▄▄
 ████████████▄
          ▐██▌
           {if(tapsea, "≈≈", "  ")}
           {if(tapsea, "≈≈", " ,")}
end
end
box THE WORLD
text Sea {deep}%
colour bright cyan on black
meter sea - 1 of 21
colour
text Night {dark}%
colour bright magenta on black
meter late - 13 of 9
colour
gap
centre {if(plug, "~ glug ~", if(deep < 1, "Mind the wet floor.", if(tapsea or tapnight, "running", "still")))}
end
colour {if(tapnight, "bright magenta on black", "grey on blue")}
box NIGHT
art centre
     ▄▄███▄▄
       ▐█▌
   ▄▄▄▄███▄▄▄▄
 ▄████████████
 ▐██▌
  {if(tapnight, "▒*", "  ")}
  {if(tapnight, "·▒", ", ")}
end
end
end
colour
row 27 * 27
button {if(tapsea, "Turn off the sea", "Run the sea")} : tapsea = 1 - tapsea; plug = 0
button {if(plug, "Put the plug back", "PULL THE PLUG")} : plug = 1 - plug; tapsea = 0; tapnight = 0
button {if(tapnight, "Turn off the night", "Run the night")} : tapnight = 1 - tapnight; plug = 0
end
foot s the sea · n the night · p the plug
key s : tapsea = 1 - tapsea; plug = 0
key n : tapnight = 1 - tapnight; plug = 0
key p : plug = 1 - plug; tapsea = 0; tapnight = 0
every 0.7 if tapsea and sea < 22 : sea = min(22, sea + 1.1); do wet
every 0.7 if tapnight and late < 22 : late = min(22, late + 0.7); do dusk
every 0.7 if plug and sea > 1 : sea = max(1, sea - 1.4); do wet
every 0.7 if plug and late > 13 : late = max(13, late - 1); do dusk
do wet : run land_line line="sea {sea} at=now over=.7"; run land_line line="move boat 19 {max(2, sea)} -6 at=now over=.7"
do dusk : run land_line line="hour {late} at=now over=.7"
when sea > 15 and said1 == 0 : said1 = 1; run land_line line="say wob \"It has reached the letterbox.\" at=now over=2.6"
when late > 20 and said2 == 0 : said2 = 1; run land_line line="say wib \"leave that one running.\" at=now over=2.6"
when plug and sea < 6 and said3 == 0 : said3 = 1; run land_line line="say wib \"there's writing on the BOTTOM.\" at=now over=2.6"
when sea <= 1 and said4 == 0 : said4 = 1; plug = 0; after 1 do hello
do hello : run land_line line="say wob \"It has been saying that all along. We had the sea on.\" at=now over=3.6"
)~~~"},
    {"under-the-cat",
     R"~~~(app Under the cat
about A cat has gone to sleep on you. Stroke her from head to tail. Your tea is over there
size 80 50
can sound
colours white on black
let deep = 40
let mins = 0
let over = 0
let held = 0
let lx = 0
let ly = 0
let tea = 0
let phone = 0
let biscuit = 0
let door = 0
let asked = 0
let words = "SHE SAT DOWN ON YOU"
let since = 0
let purr = 0
let much = 0
calc ringing = mins >= 20 and mins < 44 and phone == 0
calc knock = mins >= 62 and mins < 84 and door == 0
calc sleepy = if(deep > 60, 2, if(deep > 25, 1, 0))
calc hour = "" & (14 + floor(mins / 60)) & ":" & if(mins % 60 < 10, "0", "") & (mins % 60)
colour white on black
at 1 0
art
{hour}
end
colour {if(tea, "dark grey on black", "black on bright red")}
at 5 6
art
╭─────────╮ 
│         ├─╮
│   TEA   │ │
│         ├─╯
╰─────────╯ 
end
if tea == 0 and mins < 90
colour white on black
at 8 3
art
{if(floor(clock2 / 2) % 2, " )  )  )", "(  (  ( ")}
{if(floor(clock2 / 2) % 2, "(  (  ( ", " )  )  )")}
end
end
colour {if(ringing, if(clock2 % 2, "black on yellow", "black on brown"), "dark grey on black")}
at 25 3
art
╭───────╮
│ ───── │
│  WOB  │
│       │
│ ───── │
│   ○   │
│       │
╰───────╯
end
colour {if(biscuit, "dark grey on black", "black on brown")}
at 42 8
art
╭─────────╮
│ .  :  . │
╰─────────╯
end
colour {if(knock, "black on bright cyan", "dark grey on black")}
at 62 1
art
╭────────────╮
│            │
│  ╭──────╮  │
│  │      │  │
│  ╰──────╯  │
│          ● │
│            │
│            │
│            │
│            │
end
if knock
colour black on brown
at 52 6
art
╭───┬───╮
│   │   │
│ PARCEL│
│       │
╰───────╯
end
end
colour dark grey on black
at 0 11
art
▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔▔
end
colour black on blue
at 0 39
art
                                                                              
                                                                              
                                                                              
                                                                              
                                                                              
                                                                              
                                                                              
                                                                              
end
colour black on bright blue
at 6 37
art
╭──────────────────────────────╮╭──────────────────────────────╮
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
│                              ││                              │
end
if over == 0 or over == 1
colour black on light grey
at 28 {24 - (breath % 2)}
art
                                  
                                  
end
colour black on light grey
at 24 25
art
     ╱╱╱╱       ╱╱╱╱       ╱╱╱╱         
      ╱╱╱╱       ╱╱╱╱       ╱╱╱╱         
       ╱╱╱        ╱╱╱        ╱╱╱           
        ╱          ╱          ╱             
                                             
                                             
                                             
                                             
                                             
   ╭─────────╮                               
   │  ╷  ╷   │                               
───╰──┴──┴───╯───────────────────────────────
end
colour black on light grey
at 64 {30 - 4 * ((sleepy == 0 or much > 22) and clock2 % 2)}
art
   ╭──╮
   │  │
   │  │
───╯  │
      │
──────╯
end
colour black on light grey
at {if(sleepy == 0, 3, 7)} 23
art
{if(sleepy == 0, "▁▁▁▁▁▁", " ╱╲")}
end
colour black on light grey
at {if(sleepy == 0, 24, 22)} 23
art
{if(sleepy == 0, "▁▁▁▁▁▁", "╱╲ ")}
end
colour black on light grey
at 5 24
art
╭─────────────────────╮
│                     │
│     {if(sleepy == 2, "───", if(sleepy == 1, "───", "(●)"))}     {if(sleepy == 2, "───", "(●)")}     │
│                     │
│ ═══     ╲▄╱     ═══ │
│ ═══   ╰──┴──╯   ═══ │
│                     │
╰─────────────────────╯
end
end
if deep > 60 and over == 0
colour white on black
at 8 {17 + purr % 3}
art
{if(purr % 2, "p r r r r r", " p r r r r r")}
end
end
if over == 0
colour yellow on black
at 0 13 78 3
big {words}
end
if over == 2
colour white on black
at 0 13 78 3
big SHE GOT DOWN.
at 0 17 78 3
big IT WAS HER IDEA.
at 20 23
text You were chosen for {floor(mins / 60)} h {mins % 60} min.
at 20 25
text {if(tea, if(tea > 60, "Tea: cold. Drunk anyway.", "Tea: hot."), "Tea: over there.")}
at 20 27
text {if(phone, "Wob: said to stay where you are.", "Wob: rang. You looked at it.")}
at 20 29
text {if(biscuit, "Biscuit: yes.", "Biscuit: no.")}
at 20 31
text Parcel: next door.
at 20 34
button Sit down again : restart
end
if over == 3
colour white on black
at 0 13 78 3
big SHE LEFT.
at 0 17 78 3
big {if(asked > 1, "YOU STOOD UP.", "YOU FIDGETED.")}
at 20 24
text {if(asked > 1, "It was a parcel for next door.", "She is over there now. She is looking at you.")}
at 20 27
button Sit down again : restart
colour black on light grey
at 48 29
art
 ╱╲     ╱╲ 
╭─────────╮
│ (●) (●) │
│    ▾    │
╰─────────╯
end
at 46 34
art
               
               
               
end
end
let clock2 = 0
let breath = 0
every 0.4 : clock2 = clock2 + 1
every 1.3 if over == 0 : breath = breath + 1
every 0.6 if over == 0 : much = max(0, much - 6) if not touching; deep = max(0, deep - 1); deep = max(0, deep - 1) if ringing or knock
every 1 if over == 0 : mins = mins + 1; since = since + 1; words = if(deep > 60, "PURRING.", if(deep > 25, "DOZING.", "SHE MAY GO.")) if since > 4
every 0.3 if over == 0 and deep > 60 : purr = purr + 1; run synth action=note note={if(purr % 6 < 3, 33, 31)} ms=140
every 0.9 if over == 0 and ringing : run synth action=note note={if(clock2 % 2, 81, 85)} ms=120
every 2.5 if over == 0 and knock : run synth action=note note=76 ms=300; after 0.4 run synth action=note note=72 ms=500
when deep < 1 : over = 3
when mins >= 120 : over = 2; run synth action=note note=60 ms=200; after 0.3 run synth action=note note=67 ms=600
when mins == 20 : words = "THE PHONE."; since = 0
when mins == 62 : words = "THE DOOR."; since = 0
when mins == 84 : words = "THEY WENT AWAY." if door == 0; since = 0
when mins == 100 : words = "YOUR LEG HAS GONE."; since = 0
when not touching : held = 0
touch : do hand if over == 0
do hand : do reach if held == 0 and touchy < 12; do stroke if held == 1 and touchy > 21 and ly > 21 and touchy < 38; held = 1; lx = touchx; ly = touchy
do stroke : much = much + 1 if deep > 90; do enough if much > 60; deep = min(100, deep + 0.6) if touchx > lx and touchx - lx < 7; deep = max(1, deep - 1.5) if touchx < lx; do rough if abs(touchx - lx) > 12
do enough : deep = deep - 35; much = 0; words = "ENOUGH."; since = 0; run synth action=note note=40 ms=90
do rough : deep = max(1, deep - 6); words = "THE OTHER WAY."; since = 0
do reach : do gettea if touchx < 20; do getphone if touchx > 22 and touchx < 36; do getbiscuit if touchx > 39 and touchx < 54 and not knock; do getdoor if touchx > 58 or (knock and touchx > 50)
do lean : deep = max(0, deep - 38); since = 0; run synth action=note note=50 ms=80
do gettea : do lean if tea == 0; words = if(deep > 0, "GOT IT.", words) if tea == 0; tea = max(1, mins) if tea == 0 and deep > 0
do getphone : do lean if ringing; words = "WOB SAYS STAY." if ringing; phone = 1 if ringing and deep > 0
do getbiscuit : do lean if biscuit == 0; words = "CRUMBS ON HER." if biscuit == 0; biscuit = 1 if deep > 0
do getdoor : asked = asked + 1; since = )~~~"
     R"~~~(0; words = "THAT IS STANDING UP"; do stand if asked > 1
do stand : deep = 0
)~~~"},
    {"whale-top",
     R"~~~(app whale-top
about A monitor for one whale.
size full
colours grey on black
let paused = 0
let air = 12
let filling = 0
let krill = 0
let list beats = "8", "20", "9"
let list songs = "Low Moan | 1200 | wistful", "Click Waltz | 40 | hungry", "The Long Oooo | 3000 | homesick", "Barnacle Blues | 7 | itchy"
colour black on bright cyan
head whale-top  ·  WHALE 01 "Doreen"  ·  {clock()}
colour
row
colour bright red
box Heart
chart beats 8
text ♥ thump
end
colour bright cyan
box Lungs
meter air of 12
if filling
colour black on bright yellow
text BREATHE
colour bright cyan
else
text holding
end
end
colour
end
row 30 *
colour bright magenta
box Krill
big {krill}
text krill swallowed
end
colour bright green
box Songs
table songs 4 Song, Miles, Mood
end
colour
end
colour black on grey
foot p pause
colour
if paused
at centre 40
colour black on bright yellow
box
big PAUSED
centre PAUSED  ·  p to carry on
end
colour
end
every 1 if paused == 0 : add beats random(3, 30); limit beats 30
every 1 if paused == 0 : air = min(12, air + 4) if filling == 1; air = max(0, air - 1) if filling == 0; filling = 1 if air == 0; filling = 0 if air == 12
every 0.5 if paused == 0 : krill = krill + random(1, 9)
key p : paused = 1 - paused
)~~~"},
    {"where-is-wob",
     R"~~~(app Where is Wob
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
)~~~"},
    {"who-touched-the-heating",
     R"~~~(app Who touched the heating
about An office, a dial on the wall, and a plant you may look behind
can desk sound
size 80 50
colours dark grey on white
let set = 21
let real = 21
let plug = 0
let ever = 0
let moved = 0
let turns = 0
let last = ""
let busy = 0
let caught = 0
let long = 0
let m1 = 1
let s1 = 3
let q1 = ""
let m2 = 0
let s2 = 16
let q2 = ""
let m3 = 0
let s3 = 24
let q3 = ""
let m4 = 1
let s4 = 9
let q4 = ""
let m5 = 0
let s5 = 30
let q5 = ""
let m6 = 0
let s6 = 20
let q6 = ""
calc happy = (m1 == 0) + (m2 == 0) + (m3 == 0) + (m4 == 0) + (m5 == 0) + (m6 == 0)
colour yellow on blue
head WHO TOUCHED THE HEATING
colour
colour black on grey
at 25 2
art
╭────────────────────────────╮
│                            │
│                            │
│                            │
│                            │
│                            │
│        o THERMO o          │
╰────────────────────────────╯
end
colour {if(happy < 4 and plug, "black on black", "black on black")}
at 31 4
art
██████████████████
██████████████████
██████████████████
██████████████████
end
colour {if(happy < 4 and plug, "bright red on black", "bright green on black")}
at 33 4 16 3
big {set}°
colour black on yellow
at 27 10
button Warmer : do up
at 42 10
button Cooler : do down
colour dark grey on white
at 55 5
art
─────────────╮
             │
             │
             │
             │
             │
             │
             │
             │
             │
end
if moved == 0
colour black on bright green
at 61 6
art
 \\   |   // 
end
at 59 7
art
 _ \\  |  // _ 
   \_\\ | //_/  
end
at 61 9
art
 __\\\|///__ 
end
at 64 10
art
 \\|// 
   |   
end
colour white on red
at 63 12
art
╔═══════╗
╚╗     ╔╝
 ║     ║
 ╚═════╝
end
at 57 17
colour white on green
button Look behind it : moved = 1
colour
end
if moved
colour black on yellow
at 57 5
art
╭─────────────╮
│{if(caught, "It was you. ", "DO NOT PLUG "):12} │
│{if(caught, "They were", "IN. They will"):13}│
│{if(caught, "happy.", "be happy."):13}│
│  caretaker  │
╰─────────────╯
end
colour dark grey on white
at 71 12
art
┌───┐
│° °│
└───┘
end
if plug == 0
at 60 14
art
        ╰───╮
  ══╣▓▓├────╯
end
at 58 17
colour white on red
button Plug it in : do in
colour
end
if plug
colour white on black
at 69 11
art
╭──┴──╮
│ ▓▓▓ │
│ ▓▓▓ │
╰─────╯
end
at 58 17
colour white on blue
button Pull it out : do out
colour
end
end
colour {if(last == "Footsteps.", "bright red on white", "black on white")}
at 2 11
text {last:22}
colour black on white
at 2 3
text Pleased: {happy} of 6
at 2 5
text {repeat("☻ ", happy)}{repeat("· ", 6 - happy)}
at 2 7
text Turned {plural(turns, "time")} today
at 2 14
text {if(ever, "In the room it is", "")}
at 2 15
text {if(ever, round(real, 1) & "°", "")}
colour dark grey on grey
at 0 20
art
──────────────────────────────────────────────────────────────────────────────
end
colour {if(m1 == 0, "black on bright yellow", if(m1 == 1, "blue on bright cyan", "yellow on bright red"))}
at {7 + if(m1 == 1, (busy % 2), 0)} 23
art
  /\/\/\/  
╭─────────╮
│  {if(m1 == 0, "◠   ◠", if(m1 == 1, ">   <", "ò   ó"))}  │
│    {if(m1 == 0, "◡", if(m1 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on bright green
at {5 + if(m1 == 1, (busy % 2), 0)} 28
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 2 30
art
╒════════════════════╕
│ Bea                │
│                    │
end
colour black on white
at 3 22
text {q1:21}
colour {if(m2 == 0, "black on bright yellow", if(m2 == 1, "blue on bright cyan", "yellow on bright red"))}
at {33 + if(m2 == 1, (busy % 2), 0)} 23
art
           
╭─────────╮
│  {if(m2 == 0, "◠   ◠", if(m2 == 1, ">   <", "ò   ó"))}  │
│    {if(m2 == 0, "◡", if(m2 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on grey
at {31 + if(m2 == 1, (busy % 2), 0)} 28
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 28 30
art
╒════════════════════╕
│ Col                │
│                    │
end
colour black on white
at 29 22
text {q2:21}
colour {if(m3 == 0, "black on bright yellow", if(m3 == 1, "blue on bright cyan", "yellow on bright red"))}
at {59 + if(m3 == 1, (busy % 2), 0)} 23
art
  .-(@)-.  
╭─────────╮
│  {if(m3 == 0, "◠   ◠", if(m3 == 1, ">   <", "ò   ó"))}  │
│    {if(m3 == 0, "◡", if(m3 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on magenta
at {57 + if(m3 == 1, (busy % 2), 0)} 28
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 54 30
art
╒════════════════════╕
│ Dot                │
│                    │
end
colour black on white
at 55 22
text {q3:21}
colour {if(m4 == 0, "black on bright yellow", if(m4 == 1, "blue on bright cyan", "yellow on bright red"))}
at {7 + if(m4 == 1, (busy % 2), 0)} 36
art
    ~|~    
╭─────────╮
│  {if(m4 == 0, "◠   ◠", if(m4 == 1, ">   <", "ò   ó"))}  │
│    {if(m4 == 0, "◡", if(m4 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on bright blue
at {5 + if(m4 == 1, (busy % 2), 0)} 41
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 2 43
art
╒════════════════════╕
│ Eno                │
│                    │
end
colour black on white
at 3 35
text {q4:21}
colour {if(m5 == 0, "black on bright yellow", if(m5 == 1, "blue on bright cyan", "yellow on bright red"))}
at {33 + if(m5 == 1, (busy % 2), 0)} 36
art
 ((())))() 
╭─)))─(((─╮
│  {if(m5 == 0, "◠   ◠", if(m5 == 1, ">   <", "ò   ó"))}  │
│    {if(m5 == 0, "◡", if(m5 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on green
at {31 + if(m5 == 1, (busy % 2), 0)} 41
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 28 43
art
╒════════════════════╕
│ Fay                │
│                    │
end
colour black on white
at 29 35
text {q5:21}
colour {if(m6 == 0, "black on bright yellow", if(m6 == 1, "blue on bright cyan", "yellow on bright red"))}
at {59 + if(m6 == 1, (busy % 2), 0)} 36
art
  _______  
╭─┴─────┴─╮
│  {if(m6 == 0, "◠   ◠", if(m6 == 1, ">   <", "ò   ó"))}  │
│    {if(m6 == 0, "◡", if(m6 == 1, "≈", "o"))}    │
╰───┬─┬───╯
end
colour black on bright magenta
at {57 + if(m6 == 1, (busy % 2), 0)} 41
art
╭─────┴─┴─────╮
│ │         │ │
end
colour white on brown
at 54 43
art
╒════════════════════╕
│ Gus                │
│                    │
end
colour black on white
at 55 35
text {q6:21}
colour
do dial : turns = turns + 1; run synth action=note note={48 + set} ms=120
every 0.3 : busy = busy + 1
every 1 if plug : real = real + if(set > real, min(0.6, set - real), 0 - min(0.6, real - set)); do feel
every 1 if plug : long = long + 1; do steps if long == 24; do caretaker if long >= 30
do steps : last = "Footsteps."
do caretaker : do out; moved = 0; caught = 1; last = "The caretaker has been."
do up : set = min(30, set + 1); do dial; last = "You turned it up."; do hush if plug == 0
do down : set = max(10, set - 1); do dial; last = "You turned it down."; do hush if plug == 0
do hush : s1 = 14 + random(1, 20) if m1 != 0; q1 = pick("Better.", "Thank you.", "That is it.") if m1 != 0; m1 = 0; s2 = 14 + random(1, 20) if m2 != 0; q2 = pick("Better.", "Thank you.", "That is it.") if m2 != 0; m2 = 0; s3 = 14 + random(1, 20) if m3 != 0; q3 = pick("Better.", "Thank you.", "That is it.") if m3 != 0; m3 = 0; s4 = 14 + random(1, 20) if m4 != 0; q4 = pick("Better.", "Thank you.", "That is it.") if m4 != 0; m4 = 0; s5 = 14 + random(1, 20) if m5 != 0; q5 = pick("Better.", "Thank you.", "That is it.") if m5 != 0; m5 = 0; s6 = 14 + random(1, 20) if m6 != 0; q6 = pick("Better.", "Thank you.", "That is it.") if m6 != 0; m6 = 0
do feel : m1 = if(real < 24 - 1.2, 1, if(real > 24 + 1.2, 2, 0)); m2 = if(real < 18 - 1.2, 1, if(real > 18 + 1.2, 2, 0)); m3 = if(real < 22 - 1.2, 1, if(real > 22 + 1.2, 2, 0)); m4 = if(real < 19 - 1.2, 1, if(real > 19 + 1.2, 2, 0)); m5 = if(real < 25 - 1.2, 1, if(real > 25 + 1.2, 2, 0)); m6 = if(real < 20 - 1.2, 1, if(real > 20 + 1.2, 2, 0))
do in : plug = 1; long = 0; ever = 1; last = "It works now."; q1 = ""; s1 = 1 * 2; q2 = ""; s2 = 2 * 2; q3 = ""; s3 = 3 * 2; q4 = ""; s4 = 4 * 2; q5 = ""; s5 = 5 * 2; q6 = ""; s6 = 6 * 2
do out : plug = 0; m)~~~"
     R"~~~(1 = 0; s1 = 9 + 1 * 6; q1 = ""; m2 = 0; s2 = 9 + 2 * 6; q2 = ""; m3 = 0; s3 = 9 + 3 * 6; q3 = ""; m4 = 0; s4 = 9 + 4 * 6; q4 = ""; m5 = 0; s5 = 9 + 5 * 6; q5 = ""; m6 = 0; s6 = 9 + 6 * 6; q6 = ""; last = "Somebody has fixed it."; q3 = "They fixed it."
every 1 : s1 = s1 - 1; q1 = "" if s1 % 7 == 3 and m1 == 0; do mood1 if s1 <= 0
do mood1 : do dull1 if plug == 0; do true1 if plug
do dull1 : do fix1 if m1 != 0; do want1 if m1 == 0 and s1 <= 0
do want1 : m1 = random(1, 2); s1 = 4; q1 = if(m1 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix1 : set = set + if(m1 == 1, 1, -1); do dial; last = "Bea turned it " & if(m1 == 1, "up.", "down."); m1 = 0; s1 = random(16, 34); q1 = pick("Better.", "There.", "Much better.")
do true1 : s1 = random(4, 9); do take1 if m1 != 0
do take1 : last = "Bea turned it " & if(m1 == 1, "up.", "down.") if long < 24; set = 24; do dial; q1 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m1 == 1; q1 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m1 == 2
every 1 : s2 = s2 - 1; q2 = "" if s2 % 7 == 3 and m2 == 0; do mood2 if s2 <= 0
do mood2 : do dull2 if plug == 0; do true2 if plug
do dull2 : do fix2 if m2 != 0; do want2 if m2 == 0 and s2 <= 0
do want2 : m2 = random(1, 2); s2 = 4; q2 = if(m2 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix2 : set = set + if(m2 == 1, 1, -1); do dial; last = "Col turned it " & if(m2 == 1, "up.", "down."); m2 = 0; s2 = random(16, 34); q2 = pick("Better.", "There.", "Much better.")
do true2 : s2 = random(4, 9); do take2 if m2 != 0
do take2 : last = "Col turned it " & if(m2 == 1, "up.", "down.") if long < 24; set = 18; do dial; q2 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m2 == 1; q2 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m2 == 2
every 1 : s3 = s3 - 1; q3 = "" if s3 % 7 == 3 and m3 == 0; do mood3 if s3 <= 0
do mood3 : do dull3 if plug == 0; do true3 if plug
do dull3 : do fix3 if m3 != 0; do want3 if m3 == 0 and s3 <= 0
do want3 : m3 = random(1, 2); s3 = 4; q3 = if(m3 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix3 : set = set + if(m3 == 1, 1, -1); do dial; last = "Dot turned it " & if(m3 == 1, "up.", "down."); m3 = 0; s3 = random(16, 34); q3 = pick("Better.", "There.", "Much better.")
do true3 : s3 = random(4, 9); do take3 if m3 != 0
do take3 : last = "Dot turned it " & if(m3 == 1, "up.", "down.") if long < 24; set = 22; do dial; q3 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m3 == 1; q3 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m3 == 2
every 1 : s4 = s4 - 1; q4 = "" if s4 % 7 == 3 and m4 == 0; do mood4 if s4 <= 0
do mood4 : do dull4 if plug == 0; do true4 if plug
do dull4 : do fix4 if m4 != 0; do want4 if m4 == 0 and s4 <= 0
do want4 : m4 = random(1, 2); s4 = 4; q4 = if(m4 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix4 : set = set + if(m4 == 1, 1, -1); do dial; last = "Eno turned it " & if(m4 == 1, "up.", "down."); m4 = 0; s4 = random(16, 34); q4 = pick("Better.", "There.", "Much better.")
do true4 : s4 = random(4, 9); do take4 if m4 != 0
do take4 : last = "Eno turned it " & if(m4 == 1, "up.", "down.") if long < 24; set = 19; do dial; q4 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m4 == 1; q4 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m4 == 2
every 1 : s5 = s5 - 1; q5 = "" if s5 % 7 == 3 and m5 == 0; do mood5 if s5 <= 0
do mood5 : do dull5 if plug == 0; do true5 if plug
do dull5 : do fix5 if m5 != 0; do want5 if m5 == 0 and s5 <= 0
do want5 : m5 = random(1, 2); s5 = 4; q5 = if(m5 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix5 : set = set + if(m5 == 1, 1, -1); do dial; last = "Fay turned it " & if(m5 == 1, "up.", "down."); m5 = 0; s5 = random(16, 34); q5 = pick("Better.", "There.", "Much better.")
do true5 : s5 = random(4, 9); do take5 if m5 != 0
do take5 : last = "Fay turned it " & if(m5 == 1, "up.", "down.") if long < 24; set = 25; do dial; q5 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m5 == 1; q5 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m5 == 2
every 1 : s6 = s6 - 1; q6 = "" if s6 % 7 == 3 and m6 == 0; do mood6 if s6 <= 0
do mood6 : do dull6 if plug == 0; do true6 if plug
do dull6 : do fix6 if m6 != 0; do want6 if m6 == 0 and s6 <= 0
do want6 : m6 = random(1, 2); s6 = 4; q6 = if(m6 == 1, pick("Is there a window open?", "My hands are cold."), pick("It is very close.", "Who can work in this?"))
do fix6 : set = set + if(m6 == 1, 1, -1); do dial; last = "Gus turned it " & if(m6 == 1, "up.", "down."); m6 = 0; s6 = random(16, 34); q6 = pick("Better.", "There.", "Much better.")
do true6 : s6 = random(4, 9); do take6 if m6 != 0
do take6 : last = "Gus turned it " & if(m6 == 1, "up.", "down.") if long < 24; set = 20; do dial; q6 = pick("Who touched this?", "Who did that?", "Leave it alone.", "I have a cardigan on!") if m6 == 1; q6 = pick("Who touched this?", "It is a sauna.", "Leave it alone.", "Not again.") if m6 == 2
)~~~"},
    {"works-letter",
     R"~~~(app works-letter
about A word processor that teaches you to write a complaint.
size 76 22
colours white on blue
let step = 1
colour black on cyan
menu File
item New letter : clear body
item Post : say "Post it in the sea"
end
menu Edit
item Clear page : clear body
end
menu Help
item Help : say "Be firm. Be brief. Be wet."
end
head COMPLAINT.LET
colour white on blue
box PAGE
text Dear Sea,
gap
field body > : focus body
gap
gap
gap
gap
gap
end
colour black on cyan
box LESSON - Step {step} of 4
if step == 1
text Greet the offender by name. You have. Now breathe.
end
if step == 2
text Say what happened. Which wave, which shoe, what hour.
end
if step == 3
text Say what you want. A dry sock is not too much.
end
if step == 4
text Post it in the sea.
end
button Back : step = max(1, step - 1)
button Next : step = min(4, step + 1)
end
)~~~"},
    };
    return all;
}
}  // namespace deskapp
