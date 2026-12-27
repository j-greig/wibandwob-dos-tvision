app The sea by two
about A count of the waves that two people kept changing while it ran.
size 80
colours blues
let waves = 0
let phase = 0
let list w
let list h = "3"
every 1 : waves = waves + 1; do wave
every 0.2 : phase = phase + 1
do wave : top w "{waves} | {round(0.6 + abs(sin(waves * 1.7)) * 1.4, 1)} m | {item(moods, waves % 7 + 1)}"; add h 1 + round(abs(sin(waves * 1.7)) * 9); limit h 34; drop w 9 if count(w) > 8
list moods = "sulky", "showing off", "nearly", "for somebody else", "a repeat", "shy", "the good one"
colour black on bright yellow
head THE SEA, by two people who disagree
colour
row 26 *
box SO FAR
big {waves}
text waves since we sat down
end
colour bright cyan on black
box
dye "o▲" bright yellow
art
{repeat(" ", 18 + round(sin(phase / 9) * 9))}  ▲
{repeat(" ", 18 + round(sin(phase / 9) * 9))}o ▲▲ o
{repeat(" ", 17 + round(sin(phase / 9) * 9))}▀▀▀▀▀▀▀▀
{mid(repeat("~  ~~ ~ ", 9), phase % 8 + 1, 44)}
{mid(repeat("≈ ≈≈  ≈≈≈ ", 8), 10 - floor(phase / 2) % 10, 44)}
{mid(repeat("~~  ~ ~~~  ", 7), phase % 11 + 1, 44)}
end
end
end
colour
row * 34
box LEDGER
table w 8 Wave, Height, Mood
end
colour bright green on black
box HEIGHT
chart h 7
gap
text margin of error: one wave
end
end
colour black on bright yellow
foot Wob: Number {max(0, waves - waves % 7 - 1)} was the good one. I would not normally say.
