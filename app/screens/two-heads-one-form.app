app two-heads-one-form
about Self Assessment for one body with two heads. Both write at once. You decide whose ink counts.
size 106
colours black on brown
let q = 1
let t = 0
let tax = 2000
let pa = 0
let ga = 0
let ps = "I have brought the slips."
let gs = "I have brought a flute."
let f1 = ""
let f2 = ""
let f3 = ""
let f4 = ""
let f5 = ""
let f6 = ""
for n = 1 to 6
let w$n = 0
end
part line n label a b
text $n. $label
if q == $n
colour bright white on magenta
text {pad(mid("$a", 1, t) + if(t < len("$a"), "█", ""), 52)}
colour black on bright green
text {pad(mid("$b", 1, t) + if(t < len("$b"), "█", ""), 52)}
colour black on white
end
if q > $n
colour {if(w$n == 1, "magenta on white", if(w$n == 2, "green on white", "red on white"))}
text    {f$n}
colour black on white
gap
end
if q < $n
colour grey on white
text    . . . . . . . . . . . . . . . . . . . . . . . . .
text    . . . . . . . . . . . . . . . . . . . . . . . . .
colour black on white
end
end
colour bright yellow on black
head FORM 2H(B)  ·  SELF ASSESSMENT FOR PERSONS SHARING ONE NECK AND ONE NATIONAL INSURANCE NUMBER
colour
row 24 * 24
colour bright white on magenta
box PRUDENCE (left)
if pa < 2
art centre
  ▄▄▄▄▄▄▄▄▄▄
 █▀▀▀▀▀▀▀▀▀▀█
 █ ┌─┐  ┌─┐ █
 █ │•├──┤•│ █
 █ └─┘  └─┘ █
 █    ▐     █
 █   ────   █
 ▀▄▄▄▄▄▄▄▄▄▄▀
     ████
end
else
colour bright white on red
art centre
  ▄▄▄▄▄▄▄▄▄▄
 █▀▀▀▀▀▀▀▀▀▀█
 █ ┌─┐  ┌─┐ █
 █ │ò├──┤ó│ █
 █ └─┘  └─┘ █
 █    ▐     █
 █   ╱▔▔╲   █
 ▀▄▄▄▄▄▄▄▄▄▄▀
     ████
end
colour bright white on magenta
end
gap
text "{ps}"
gap
text Temper
meter pa of 3
end
colour black on white
box HM REVENUE & CUSTOMS
use line 1 "FULL NAME OF TAXPAYER" "Prudence Margaret Vail" "Gus (just Gus) (the Great)"
use line 2 "OCCUPATION" "Actuary, grade II" "Harpist, resting since 2019"
use line 3 "INCOME THIS YEAR" "41,300.00 pounds. See slips." "Some soup. A man gave me a coat."
use line 4 "DEPENDANTS" "None whatsoever." "One moth, Alan. He is studying."
use line 5 "ALLOWABLE EXPENSES" "Stationery, 14.20" "The harp. Its cart. Its feelings."
use line 6 "DECLARATION" "True, complete and in black ink." "True in the way that songs are."
end
colour black on bright green
box GUS (right)
if ga < 2
art centre
   ≈≈≈≈≈≈≈≈
 ≈≈▄▄▄▄▄▄▄▄≈≈
 ≈█        █≈
 ≈█  ◕  ◕  █≈
 ≈█ ░    ░ █≈
 ≈█    ▌   █≈
  █  ╲▁▁╱  █
  ▀▄▄▄▄▄▄▄▄▀
     ████
end
else
colour black on bright red
art centre
   ≈≈≈≈≈≈≈≈
 ≈≈▄▄▄▄▄▄▄▄≈≈
 ≈█  ╲  ╱  █≈
 ≈█  ◉  ◉  █≈
 ≈█ ░    ░ █≈
 ≈█    ▌   █≈
  █  ╱▔▔╲  █
  ▀▄▄▄▄▄▄▄▄▀
     ████
end
colour black on bright green
end
gap
text "{gs}"
gap
text Temper
meter ga of 3
end
end
if q <= 6
row
colour bright white on magenta
button Ink PRUDENCE (p) : do left
colour black on bright green
button Ink GUS (g) : do right
colour bright yellow on red
button Let them fight (f) : do fight
end
end
colour bright white on black
foot Box {min(q, 6)} of 6  ·  tax due so far: £{tax}  ·  penalties apply to the whole body
colour
if q > 6
at centre 52
colour bright white on red
box ▓ ASSESSMENT ▓
colour bright white on red
centre TAX DUE, IN POUNDS
big {max(0, tax)}
gap
centre {if(tax > 2600, "PAYABLE BY BOTH HEADS. Prudence has already set up the standing order.", if(tax < 1400, "Very small. HMRC would like a word about the moth.", "A compromise. Neither head will speak to the other until April."))}
gap
centre Signed: {f1}
gap
colour black on white
button Amend the return : restart
end
colour
end
every 0.05 if q <= 6 and t < 40 : t = t + 1
do left : do lf if t > 8
do right : do rf if t > 8
do fight : do ff if t > 8
do lf : f1 = "Prudence Margaret Vail" if q == 1; w1 = 1 if q == 1; f2 = "Actuary, grade II" if q == 2; w2 = 1 if q == 2; f3 = "41,300.00 pounds. See slips." if q == 3; w3 = 1 if q == 3; f4 = "None whatsoever." if q == 4; w4 = 1 if q == 4; f5 = "Stationery, 14.20" if q == 5; w5 = 1 if q == 5; f6 = "True, complete and in black ink." if q == 6; w6 = 1 if q == 6; pa = max(0, pa - 1); ga = min(3, ga + 1); ps = pick(pyes); gs = pick(gno); tax = tax + item(pcost, q); do next
do rf : f1 = "Gus (just Gus) (the Great)" if q == 1; w1 = 2 if q == 1; f2 = "Harpist, resting since 2019" if q == 2; w2 = 2 if q == 2; f3 = "Some soup. A man gave me a coat." if q == 3; w3 = 2 if q == 3; f4 = "One moth, Alan. He is studying." if q == 4; w4 = 2 if q == 4; f5 = "The harp. Its cart. Its feelings." if q == 5; w5 = 2 if q == 5; f6 = "True in the way that songs are." if q == 6; w6 = 2 if q == 6; ga = max(0, ga - 1); pa = min(3, pa + 1); gs = pick(gyes); ps = pick(pno); tax = tax + item(gcost, q); do next
do ff : f1 = "~~~ torn, inky, illegible ~~~" if q == 1; w1 = 3 if q == 1; f2 = "~~~ torn, inky, illegible ~~~" if q == 2; w2 = 3 if q == 2; f3 = "~~~ torn, inky, illegible ~~~" if q == 3; w3 = 3 if q == 3; f4 = "~~~ torn, inky, illegible ~~~" if q == 4; w4 = 3 if q == 4; f5 = "~~~ torn, inky, illegible ~~~" if q == 5; w5 = 3 if q == 5; f6 = "~~~ torn, inky, illegible ~~~" if q == 6; w6 = 3 if q == 6; pa = 3; ga = 3; ps = "That was MY pen."; gs = "I bit the form."; tax = tax + 250; do next
list pyes = "Obviously.", "Thank you. Noted.", "I shall file that.", "Correct. As usual."
list pno = "That is not a number.", "They will audit us.", "I share a LIVER with this.", "Put it on record that I sighed."
list gyes = "ha HA.", "You get me.", "Alan will be thrilled.", "A triumph for song."
list gno = "You've killed it.", "So grey. So grey.", "I'm humming until April.", "Coward's ink."
list pcost = "0", "0", "900", "0", "-20", "0"
list gcost = "50", "-100", "-900", "-300", "-600", "400"
do next : q = q + 1; t = 0; ring if q == 7
key p : do left if q <= 6
key g : do right if q <= 6
key f : do fight if q <= 6
