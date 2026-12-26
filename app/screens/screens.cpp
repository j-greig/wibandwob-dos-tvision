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
