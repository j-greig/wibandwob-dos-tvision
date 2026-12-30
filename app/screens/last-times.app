app Last times
about Departures: the last time of each thing, after it has left. Space is the next one, h holds, s sits
size 80 50
colours yellow on black
let a = ""
let b = ""
let c = ""
let d = ""
let n = 0
let hold = 0
let wx = 62
let still = 0
head DEPARTURES                                                         PLATFORM 2
gap
colour yellow
big {a}
gap
big {b}
gap
colour white
big {c}
gap
big {d}

do clear : flip a = ""; flip b = ""; flip c = ""; flip d = ""
do one : flip a = "The last carry"; flip b = "asleep to bed"; flip c = "Left 19:42"; flip d = "Not announced"
do two : flip a = "The last 'are we"; flip b = "nearly there?'"; flip c = "Left a back seat"; flip d = "Told to hush"
do three : flip a = "The last 'mind how"; flip b = "you go'"; flip c = "Left a doorstep"; flip d = "Waving"
do button : hold = 1; after 0.6 hold = 0; flip a = "This button"; flip b = "is not connected"; flip c = "to anything"; flip d = ""
do sit : still = 1
do none : flip a = "No departures"; flip b = "at present"; flip c = ""; flip d = ""
do next : n = n % 4 + 1; do one if n == 1; do two if n == 2; do three if n == 3; do none if n == 4

every 0.1 if still and wx > 37 : wx = wx - 1
start : after 6 do next if n == 0
key space : do next
key h : do button
key s : do sit

colour dark gray
at 1 45
text ══════════════════════════════════════════════════════════════════════════════
at 1 18
text ══════════════╤════════════════════════════════════════════════╤══════════════
colour brown
at 20 40
art
╔════════════════════════════╗
╚═╤════════════════════════╤═╝
  │                        │
  │                        │
  ┴                        ┴
end
colour {if(hold, "white on red", "bright red")}
at 5 34
art
╭──────╮
│ HOLD │
│ (  ) │
╰──┬┬──╯
end
colour bright red
at 8 38
art
││
││
││
││
││
││
┴┴
end
colour cyan
at 12 40
art
  ╭──╮
┌─┴──┴─┐
│ ──── │
│      │
└──────┘
end
colour bright magenta
at 23 31
art
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    ◡    │
└────┬────┘
     │
     │
     │
     │
 ┌───┴───┐
 │       │
 │       │
 │       │
 ┘       └
end
colour yellow
if wx > 37
at {wx} 31
art
╭─┐     ╭─┐
│○│     │◕│
│ └─────┘ │
│    ─    │
└────┬────┘
     │
     │
     │
     │
     │
 ╱───┴───╲
 │       │
 │       │
 ┘       └
end
end
if wx == 37
at 37 31
art
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    ─    │
└────┬────┘
     │
     │
     │
     │
 ┌───┴───┐
 │       │
 │       │
 │       │
 ┘       └
end
end
