app Keep off the grass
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
do fence : make park "x" 1 13; make park "x" 2 13; make park "x" 3 13; make park "x" 4 13; make park "x" 5 13; make park "x" 6 13; make park "x" 7 13; make park "x" 8 13; make park "x" 9 13; make park "x" 10 13; make park "x" 11 13; make park "x" 12 13; make park "x" 13 13; make park "x" 14 13; make park "x" 15 13; make park "x" 16 13; make park "x" 17 13; make park "x" 18 13; make park "x" 19 13; make park "x" 20 13; make park "x" 21 13; make park "x" 22 13; make park "x" 23 13; make park "x" 24 13; make park "x" 25 13; make park "x" 26 13; make park "x" 27 13; make park "x" 28 13; make park "x" 29 13; make park "x" 30 13; make park "x" 31 13; make park "x" 32 13; make park "x" 33 13; make park "x" 34 13; make park "x" 35 13; make park "x" 36 13; make park "x" 40 13; make park "x" 41 13; make park "x" 42 13; make park "x" 43 13; make park "x" 44 13; make park "x" 45 13; make park "x" 46 13; make park "x" 47 13; make park "x" 48 13; make park "x" 49 13; make park "x" 50 13; make park "x" 51 13; make park "x" 52 13; make park "x" 53 13; make park "x" 54 13; make park "x" 55 13; make park "x" 56 13; make park "x" 57 13; make park "x" 58 13; make park "x" 59 13; make park "x" 60 13; make park "x" 61 13; make park "x" 62 13; make park "x" 63 13; make park "x" 64 13; make park "x" 65 13; make park "x" 66 13; make park "x" 67 13; make park "x" 68 13; make park "x" 69 13; make park "x" 70 13; make park "x" 71 13; make park "x" 72 13; make park "x" 73 13; make park "x" 74 13; make park "x" 75 13; make park "x" 76 13; make park "x" 77 13; make park "x" 78 13
do pave : paving = 1; swap park "x" ","; swap park "=" "," ; swap park "1" ","; swap park "2" ","; swap park "3" ","; swap park "4" ","; swap park "5" ","; swap park "6" ","; swap park ":" "="; swap park "-" ","
do night : night = 1; swap park "a" ""; swap park "b" ""; swap park "c" ""; swap park "d" ""; swap park "w" ""; swap park "v" ""; swap park "," "n"; swap park "-" "n"; swap park ":" "n"; swap park "=" "p"; after 1.2 make park "w" 36 31
gap
gap
colour {if(who == "wib", "bright magenta", "bright cyan")}
big {l1}
big {l2}
big {l3}
