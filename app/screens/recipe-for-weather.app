app recipe-for-weather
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
