app committee-of-one
about Six windows that disagree.
size 78 20
colours white on black
let a0 = 0
let w0 = "Not a penny."
let a1 = 0
let w1 = "No more ponds."
let a2 = 0
let w2 = "Biscuits are a trap."
let a3 = 0
let w3 = "Rain. Disagree."
let a4 = 0
let w4 = "Orange? Never."
let a5 = 0
let w5 = "I object to all."
head THE COMMITTEE OF ONE
row
colour yellow on red
box Treasury
text {w0}
gap
button Spend : do p0
end
colour black on bright green
box Parks
text {w1}
gap
button Plant : do p1
end
colour white on magenta
box Snacks
text {w2}
gap
button Chew : do p2
end
colour
end
row
colour black on bright cyan
box Weather
text {w3}
gap
button Forecast : do p3
end
colour bright yellow on blue
box Rhymes
text {w4}
gap
button Rhyme : do p4
end
colour black on yellow
box Objections
text {w5}
gap
button Object : do p5
end
colour
end
foot {a0+a1+a2+a3+a4+a5} of 6 agree
do p0 : w1 = if(a1, "No again.", "Ponds are lovely."); a1 = 1 - a1; w2 = if(a2, "Biscuits are a trap.", "Biscuits for all."); a2 = 1 - a2
do p1 : w2 = if(a2, "No again.", "Biscuits for all."); a2 = 1 - a2; w3 = if(a3, "Rain. Disagree.", "Sunny with consent."); a3 = 1 - a3
do p2 : w3 = if(a3, "No again.", "Sunny with consent."); a3 = 1 - a3; w4 = if(a4, "Orange? Never.", "Door hinge. Yes."); a4 = 1 - a4
do p3 : w4 = if(a4, "No again.", "Door hinge. Yes."); a4 = 1 - a4; w5 = if(a5, "I object to all.", "Objection withdrawn."); a5 = 1 - a5
do p4 : w5 = if(a5, "No again.", "Objection withdrawn."); a5 = 1 - a5; w0 = if(a0, "Not a penny.", "Fine, a penny."); a0 = 1 - a0
do p5 : w0 = if(a0, "No again.", "Fine, a penny."); a0 = 1 - a0; w1 = if(a1, "No more ponds.", "Ponds are lovely."); a1 = 1 - a1
