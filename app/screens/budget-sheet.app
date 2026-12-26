app budget-sheet
about Accounts for a small ghost train.
size 60
colours black on grey
let list costs = "Coal | 40", "Sheets | 12", "Screaming | 8"
let what = ""
let cost = ""
let ok = 0
colour white on red
head GHOSTCALC 2.0   ·   THE SMALL GHOST TRAIN
colour
gap
box RUNNING COSTS
table costs 10 Item, Pounds
line
text Total {money(sum(costs, 2))}
end
box NEW LINE
field what Item : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
field cost Pounds : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
button Put it in : ok = what != "" and cost != ""; add costs what + " | " + cost if ok; clear what if ok; clear cost if ok
end
colour white on red
foot Mind the tunnel. Enter or Put it in.
colour
