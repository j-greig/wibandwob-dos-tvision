app Under the cat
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
do getdoor : asked = asked + 1; since = 0; words = "THAT IS STANDING UP"; do stand if asked > 1
do stand : deep = 0
