// Tools that come with the page. Each works with no AI at all, and shows an agent how one is written.
export const READY = [
  {
    kind: "counter", wish: "A queue board that gives out numbers and shows who is next",
    text: `app Queue board
about Gives out numbers and shows who is next
colours white on blue
size 40
can sound
keep serving = 0
keep given = 0
head NOW SERVING
gap
colour yellow on blue
big {pad(serving, -3)}
colour
gap
centre {if(given > serving, (given - serving) & " waiting", "Nobody is waiting")}
gap
button Next please : ring if serving < given; serving = serving + 1 if serving < given
button Give a number : given = given + 1
button Start again : serving = 0; given = 0
foot Last number given: {given}`,
  },
  {
    kind: "money", wish: "A till for our cake stall that works out the change",
    text: `app Cake stall
about Adds up a sale and gives the change
colours yellow on brown
size 40
let cakes = 0
let teas = 0
let paid = 0
keep till = 0
calc total = cakes * 2.5 + teas * 1.2
head CAKE 2.50   TEA 1.20
gap
big {pad(money(total), -7)}
gap
text {cakes} cake, {teas} tea
button + Cake : cakes = cakes + 1
button + Tea : teas = teas + 1
button Clear : cakes = 0; teas = 0; paid = 0
gap
text Paid with
button 5 : paid = paid + 5
button 10 : paid = paid + 10
button 20 : paid = paid + 20
colour white
text {if(paid == 0, " ", if(paid >= total, "Change " & money(paid - total), "Not enough"))}
colour
button Sold : till = till + total; cakes = 0; teas = 0; paid = 0
foot In the till: {money(till)}`,
  },
  {
    kind: "laps", wish: "Count lengths for four swimmers",
    text: `app Lap counter
about Counts lengths for four swimmers
colours black on cyan
size 40
keep a = 0
keep b = 0
keep c = 0
keep d = 0
keep goal = 40
part lane who v
row 6 * 12
text $who
meter $v of goal
button $who {$v} : $v = min(goal, $v + 1)
end
end
head LENGTHS, {goal} EACH
gap
use lane Amina a
use lane Ben b
use lane Chloe c
use lane Dev d
text {if(a + b + c + d >= goal * 4, "Everybody is done", (goal * 4 - a - b - c - d) & " lengths to go")}
button Start again : a = 0; b = 0; c = 0; d = 0`,
  },
  {
    kind: "timer", wish: "A timer that gives each speaker three minutes",
    text: `app Speaker timer
about Gives each speaker the same time and rings at the end
colours white on red
size 40
can sound
keep minutes = 3
let left = 0
let going = 0
let speaker = 1
start : left = minutes * 60
head SPEAKER {speaker}
gap
big {pad(mmss(left), -7)}
gap
meter left of minutes * 60
gap
button {if(going, "Pause", "Start")} : going = not going
button Next speaker : speaker = speaker + 1; left = minutes * 60; going = 0
button Minutes + : minutes = min(9, minutes + 1); left = minutes * 60; going = 0
button Minutes - : minutes = max(1, minutes - 1); left = minutes * 60; going = 0
every 1 if going and left > 0 : left = left - 1; ring if left == 0; going = 0 if left == 0
foot {if(left == 0, "Time is up. Thank you.", minutes & " minutes each")}`,
  },
  {
    kind: "list", wish: "Keep track of who borrowed which key",
    text: `app Who has the keys
about Keeps track of who borrowed which key
colours white on green
size 40
let key = ""
let who = ""
list out
head WHO HAS THE KEYS
field key Key
field who Taken by
button Taken : add out "{key} | {who} | {clock()}" if key != "" and who != ""; key = "" if who != ""; who = "" if key == ""
button Brought back : drop out if count(out) > 0
gap
table out 7 Key, Who, Since
foot {if(count(out) == 0, "All the keys are here", count(out) & " out. Choose one, then Brought back")}`,
  },
  {
    kind: "cards", wish: "Flash cards for Spanish words",
    text: `app Spanish words
about Turns over one word at a time and counts the ones you know
colours white on magenta
size 40
list words = "the bread | el pan", "the milk | la leche", "the egg | el huevo", "the apple | la manzana"
let n = 1
let shown = 0
keep known = 0
head WORD {n} OF {count(words)}
gap
centre {cell(words, n, 1)}
gap
colour yellow on magenta
centre {if(shown, cell(words, n, 2), "?")}
colour
gap
button Turn over : shown = not shown
button I knew it : known = known + 1; shown = 0; n = if(n < count(words), n + 1, 1)
button Next : shown = 0; n = if(n < count(words), n + 1, 1)
foot You knew {known}`,
  },
];

// More ways to write one, for an agent only: the page does not show these.
export const MORE = [
  {
    kind: "scores", text: `app Score board
about Keeps the score of two teams, who can change ends
colours white on blue
size 40
keep home = 0
keep away = 0
keep swapped = 0
row 18 *
centre {if(swapped, "AWAY", "HOME")}
centre {if(swapped, "HOME", "AWAY")}
end
row 18 *
big {pad(if(swapped, away, home), -2)}
big {pad(if(swapped, home, away), -2)}
end
gap
button Home + : home = home + 1
button Away + : away = away + 1
button Home - : home = max(0, home - 1)
button Away - : away = max(0, away - 1)
button Change ends : swapped = not swapped
button Start again : home = 0; away = 0; swapped = 0
foot {if(home == away, "Level", if(home > away, "Home leads", "Away leads"))}`,
  },
  {
    kind: "draw", text: `app Who goes next
about Draws one name at a time and never the same one twice
colours yellow on magenta
size 40
list names = "Ana", "Bo", "Cy", "Dee"
list done
let n = 0
let now = "?"
let drawing = 0
head {count(names) - count(done)} STILL TO DRAW
gap
big {if(drawing, "?", now)}
gap
button Draw : drawing = count(done) < count(names)
button Start again : clear done; now = "?"
every 0.1 if drawing : n = random(1, count(names)); now = item(names, n); drawing = item(done, find(done, now)) == now; add done now if not drawing
gap
show done 6
foot {if(count(done) == count(names), "Everybody has been drawn", "Press Draw")}`,
  },
  {
    kind: "quiz", text: `app Times tables
about Asks a sum, checks the answer and keeps the score
colours white on green
size 40
let a = 2
let b = 3
let answer = ""
let good = 0
let says = "Type the answer, then Check"
keep right = 0
keep asked = 0
start : a = random(2, 10); b = random(2, 10)
head {right} RIGHT OUT OF {asked}
gap
big {a} x {b}
gap
field answer Answer
button Check : do mark if answer != ""
do mark : good = answer == a * b; says = if(good, "Yes! " & a * b, "Not yet, try again"); asked = asked + 1; answer = ""; do next if good
do next : right = right + 1; a = random(2, 10); b = random(2, 10)
button Skip : says = "It was " & a * b; a = random(2, 10); b = random(2, 10); answer = ""
gap
centre {says}
button Start again : right = 0; asked = 0; says = "Type the answer, then Check"`,
  },
  {
    kind: "order", text: `app Who goes when
about Puts the names you type in a fair random order
colours white on blue
size 40
let who = ""
list names
list order
let next = ""
let mixing = 0
head WHO GOES WHEN
field who Name
button Add : say "{who} is there already" if who != "" and item(names, find(names, who)) == who; do put if who != "" and item(names, find(names, who)) != who
do put : add names who; who = ""
button Mix : clear order; mixing = count(names) > 0
button Start again : clear names; clear order; mixing = 0
every 0.1 if mixing : next = item(names, random(1, count(names))); add order next if item(order, find(order, next)) != next; mixing = count(order) < count(names)
gap
show names 4
text IN THIS ORDER
show order 6
foot {if(mixing, "Mixing...", plural(count(names), "name"))}`,
  },
  {
    kind: "surprise", text: `app Musical chairs
about Stops the music at a moment nobody can guess
colours white on magenta
size 40
can sound
let left = 0
let going = 0
let says = "Press Start with the music"
keep rounds = 0
head MUSICAL CHAIRS
gap
big {if(going, "DANCE", "STOP")}
gap
centre {says}
gap
button Start : do begin if not going
button Stop now : going = 0; says = "Stopped"
do begin : left = random(10, 40); going = 1; says = "Listen..."
every 1 if going : left = left - 1; do finish if left <= 0
do finish : going = 0; rounds = rounds + 1; says = "Find a chair!"; ring
foot Rounds: {rounds}`,
  },
  {
    kind: "signup", text: `app Trip sign-up
about Takes names for a trip with 8 seats
colours white on blue
size 40
let who = ""
let phone = ""
list going
calc free = 8 - count(going)
head SEATS LEFT: {free}
field who Name
field phone Phone
button Join : say "The trip is full" if free == 0 and who != ""; do join if free > 0 and who != ""
do join : add going "{who} | {phone}"; who = ""; phone = ""
button Take off : drop going if count(going) > 0
gap
table going 8 Name, Phone
foot {if(free == 0, "The trip is full", "Choose a name, then Take off")}`,
  },
  {
    kind: "split", text: `app Share the cost
about Shares a cost between people
colours yellow on brown
size 40
let cost = ""
let people = 2
let extra = 0
calc total = cost * (1 + extra / 100)
head SHARE THE COST
field cost Cost
text Between {people}
button - : people = max(1, people - 1)
button + : people = people + 1
gap
text With {extra}% on top: {money(total)}
button None : extra = 0
button 10% : extra = 10
button 20% : extra = 20
gap
text Each pays
big {pad(money(total / people), -7)}
button Clear : cost = ""; people = 2; extra = 0`,
  },
  {
    kind: "checklist", text: `app Before we open
about A list of jobs to tick, and how many are left
colours black on cyan
size 40
let door = 0
let urn = 0
let float = 0
calc done = door + urn + float
head BEFORE WE OPEN
gap
check door Unlock the side door
check urn Fill the urn
check float Count the float
gap
meter done of 3
button Start again : door = 0; urn = 0; float = 0
foot {if(done == 3, "Everything is done", (3 - done) & " still to do")}`,
  },
];
export const KINDS = [...READY, ...MORE].map((r) => r.kind);
