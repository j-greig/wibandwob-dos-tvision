app museum-of-buttons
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
