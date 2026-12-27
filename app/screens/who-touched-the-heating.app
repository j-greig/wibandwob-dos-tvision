app Who touched the heating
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
do out : plug = 0; m1 = 0; s1 = 9 + 1 * 6; q1 = ""; m2 = 0; s2 = 9 + 2 * 6; q2 = ""; m3 = 0; s3 = 9 + 3 * 6; q3 = ""; m4 = 0; s4 = 9 + 4 * 6; q4 = ""; m5 = 0; s5 = 9 + 5 * 6; q5 = ""; m6 = 0; s6 = 9 + 6 * 6; q6 = ""; last = "Somebody has fixed it."; q3 = "They fixed it."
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
