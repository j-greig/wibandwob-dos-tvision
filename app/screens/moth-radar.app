app moth-radar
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
do holdD : add radio "KEITH: Holding. Reluctantly. Around what, though." if cleared == "D"; swap scope "d" "D"; cleared = "" if cleared == "D"
do landD : swap scope "d" ","; doneD = 1; landed = landed + 1; cleared = ""; add radio "KEITH: Landed. I am never leaving."; say "All four moths are on one lamp. The lamp is now mostly moth. Good night." if landed == 4
do bumpD : bumps = bumps + 1; add radio "PANIC: Keith has bumped the lamp without clearance."
do flick : lamp = 1 - lamp; add radio "TOWER: Lamp on. Resume wanting it." if lamp; do dark if not lamp
do dark : swap scope "a" "A"; swap scope "b" "B"; swap scope "c" "C"; swap scope "d" "D"; cleared = ""; add radio "TOWER: Lamp off. All moths, please forget what you were doing."
