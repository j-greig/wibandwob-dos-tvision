app tea-reactor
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
