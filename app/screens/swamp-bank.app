app swamp-bank
about BOGNET 1989, online banking for people who live in a swamp
size 80
colours yellow on green
let in = 0
let pin = ""
list accts = "Current (damp) | 212", "Savings (wet) | 1400", "Toad Bond | 60"
list log = "Welcome. Please wipe your feet.", "23/11 Heron withdrew 40. Was not a customer."
let amt = "10"
let a = 0
let b = 0
let half = 0
let sunk = 0
menu Account
item Log off : in = 0; clear pin
item Close account : say "To close an account, visit the branch. The branch sank in March."
end
menu Help
item What is a gulp : say "The swamp's currency. One gulp = one fly, or two smaller flies who agree."
item Speak to a person : say "Deborah is a newt. Deborah will be with you after winter."
end
colour black on bright green
head ▓▒░ BOGNET '89 ░▒▓  FIRST SWAMP MUTUAL  ░ 1200 BAUD ░
colour
if in == 0
gap
dye "█▀▄" bright yellow
art centre
▄▀▀▀▀ █     █ ▄▀▀▀▄ █▄   ▄█ █▀▀▀▄    █▀▀▀▄ ▄▀▀▀▄ █▄    █ █   ▄▀
▀▄▄▄  █     █ █▄▄▄█ █ ▀▄▀ █ █▄▄▄▀    █▄▄▄▀ █▄▄▄█ █ ▀▄  █ █▄▄▀
    █ █ ▄█▄ █ █   █ █  ▀  █ █        █   █ █   █ █   ▀▄█ █  ▀▄
▀▀▀▀   ▀   ▀  ▀   ▀ ▀     ▀ ▀        ▀▀▀▀  ▀   ▀ ▀     ▀ ▀    ▀
end
gap
dye "@" bright yellow
dye "()_<>^" bright green
dye "~" bright cyan
dye "|#\/" brown
art centre
       | |                  @..@                  | |
       |#|                 (----)                 |#|
   \|  |#|  |/            ( >__< )            \|  |#|  |/
    \| |#| |/             ^^ ~~ ^^             \| | | |/
 ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
end
gap
centre Your PIN is four of anything. Frogs: count legs.
row 24 32 *
text
box 1200 BAUD MODEM
field pin PIN : do dial
button DIAL IN : do dial
end
text
end
gap
else
gap
row 44 *
box YOUR HOLDINGS (GULPS)
table accts 4 Account, Gulps
line
colour bright yellow
text NET WORTH: {sum(accts, 2)} gulps
colour bright green
text Swallowed by the bog so far: {sunk}
colour
meter sunk of 100
end
box TELLER
text Pick an account at left.
field amt Gulps
colour black on bright green
button PAY IN : put accts, at(accts), 2, cell(accts, at(accts), 2) + abs(floor(amt)); add log "26/12/89 Paid in " + abs(floor(amt)) + " to " + cell(accts, at(accts), 1) + ". Still damp."
button TAKE OUT : do take
colour white on brown
button DREDGE : do dredge
colour bright green on green
art
      _.-~~~-._     .--.
 ~~~~(_o_____o_)~~~~\__/~~~~~~
end
colour
end
end
box STATEMENT
tint BOG black on bright green
tint NO: white on red
feed log 5
end
end
colour black on bright green
ticker ★ RATES: Savings -2% (it sinks) ★ NEW: Lily-pad mortgages, subject to frog ★ Do NOT bank by eel ★ Our vault is 4 feet down and getting lower ★
foot F1 help   Interest is paid to the bog, not by it
colour
do dial : in = 1 if len(pin) == 4; say "Four. A heron could manage four." if len(pin) != 4
do take : a = abs(floor(amt)); b = cell(accts, at(accts), 2); add log "NO: " + cell(accts, at(accts), 1) + " has " + b + ". You asked for " + a + "." if b < a; add log "26/12/89 Took " + a + " gulps. Handed over wet." if b >= a; put accts, at(accts), 2, b - a if b >= a
do dredge : half = floor(sunk / 2); add log "NO: nothing to dredge. Only a boot." if sunk == 0; add log "Dredged up " + half + ". The other half is a turtle's now." if sunk > 0; put accts, 1, 2, cell(accts, 1, 2) + half if sunk > 0; sunk = 0
every 6 if in and cell(accts, 1, 2) > 0 : put accts, 1, 2, cell(accts, 1, 2) - 1; sunk = sunk + 1; add log "BOG TAX: 1 gulp has gone under."
key f1 : say "Choose an account, type Gulps, then PAY IN or TAKE OUT. DREDGE gets half of what sank."
