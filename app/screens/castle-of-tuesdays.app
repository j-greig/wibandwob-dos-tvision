app castle-of-tuesdays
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
