app chat-with-lift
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
