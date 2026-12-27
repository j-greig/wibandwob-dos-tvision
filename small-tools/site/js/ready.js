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
