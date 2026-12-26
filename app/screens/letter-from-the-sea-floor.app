app letter-from-the-seafloor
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
