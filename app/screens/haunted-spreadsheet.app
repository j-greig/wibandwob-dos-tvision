app haunted-spreadsheet
about A spreadsheet where the numbers are frightened of one cell
size 74
colours black on grey
let cx = 2
let cy = 2
let towel = 0
let dread = 1
let shake = 0
let brave = 0
let dels = 0
let new = 0
let note = "D4 is quiet. Too quiet, say B4 and C3."
calc val = 0
let v21 = 410
let v31 = 410
let v41 = 410
let v51 = 425
let v22 = 12
let v32 = 14
let v42 = 11
let v52 = 19
let v23 = 30
let v33 = 28
let v43 = 33
let v53 = 30
let v24 = 22
let v34 = 25
let v54 = 27
let v25 = 5
let v35 = 0
let v45 = 48
let v55 = 5
let v26 = 9
let v36 = 9
let v46 = 31
let v56 = 9
calc p21 = not towel and 3 <= dread and brave != 21
calc s21 = if(p21, if(shake, pad(v21, 11), pad(" " + v21, 11)), pad(pad(v21, -8), 11))
calc p31 = not towel and 3 <= dread and brave != 31
calc s31 = if(p31, if(shake, pad(v31, 11), pad(" " + v31, 11)), pad(pad(v31, -8), 11))
calc p41 = not towel and 3 <= dread and brave != 41
calc s41 = if(p41, if(shake, "   '" + v41 + "'    ", "    '" + v41 + "'   "), pad(pad(v41, -8), 11))
calc p51 = not towel and 3 <= dread and brave != 51
calc s51 = if(p51, if(shake, pad(v51, -11), pad(v51 + " ", -11)), pad(pad(v51, -8), 11))
calc p22 = not towel and 2 <= dread and brave != 22
calc s22 = if(p22, if(shake, pad(v22, 11), pad(" " + v22, 11)), pad(pad(v22, -8), 11))
calc p32 = not towel and 2 <= dread and brave != 32
calc s32 = if(p32, if(shake, pad(v32, 11), pad(" " + v32, 11)), pad(pad(v32, -8), 11))
calc p42 = not towel and 2 <= dread and brave != 42
calc s42 = if(p42, if(shake, "   '" + v42 + "'    ", "    '" + v42 + "'   "), pad(pad(v42, -8), 11))
calc p52 = not towel and 2 <= dread and brave != 52
calc s52 = if(p52, if(shake, pad(v52, -11), pad(v52 + " ", -11)), pad(pad(v52, -8), 11))
calc p23 = not towel and 2 <= dread and brave != 23
calc s23 = if(p23, if(shake, pad(v23, 11), pad(" " + v23, 11)), pad(pad(v23, -8), 11))
calc p33 = not towel and 1 <= dread and brave != 33
calc s33 = if(p33, if(shake, pad(v33, 11), pad(" " + v33, 11)), pad(pad(v33, -8), 11))
calc p43 = not towel and 1 <= dread and brave != 43
calc s43 = if(p43, if(shake, "   '" + v43 + "'    ", "    '" + v43 + "'   "), pad(pad(v43, -8), 11))
calc p53 = not towel and 1 <= dread and brave != 53
calc s53 = if(p53, if(shake, pad(v53, -11), pad(v53 + " ", -11)), pad(pad(v53, -8), 11))
calc p24 = not towel and 2 <= dread and brave != 24
calc s24 = if(p24, if(shake, pad(v24, 11), pad(" " + v24, 11)), pad(pad(v24, -8), 11))
calc p34 = not towel and 1 <= dread and brave != 34
calc s34 = if(p34, if(shake, pad(v34, 11), pad(" " + v34, 11)), pad(pad(v34, -8), 11))
calc p54 = not towel and 1 <= dread and brave != 54
calc s54 = if(p54, if(shake, pad(v54, -11), pad(v54 + " ", -11)), pad(pad(v54, -8), 11))
calc p25 = not towel and 2 <= dread and brave != 25
calc s25 = if(p25, if(shake, pad(v25, 11), pad(" " + v25, 11)), pad(pad(v25, -8), 11))
calc p35 = not towel and 1 <= dread and brave != 35
calc s35 = if(p35, if(shake, pad(v35, 11), pad(" " + v35, 11)), pad(pad(v35, -8), 11))
calc p45 = not towel and 1 <= dread and brave != 45
calc s45 = if(p45, if(shake, "   '" + v45 + "'    ", "    '" + v45 + "'   "), pad(pad(v45, -8), 11))
calc p55 = not towel and 1 <= dread and brave != 55
calc s55 = if(p55, if(shake, pad(v55, -11), pad(v55 + " ", -11)), pad(pad(v55, -8), 11))
calc p26 = not towel and 2 <= dread and brave != 26
calc s26 = if(p26, if(shake, pad(v26, 11), pad(" " + v26, 11)), pad(pad(v26, -8), 11))
calc p36 = not towel and 2 <= dread and brave != 36
calc s36 = if(p36, if(shake, pad(v36, 11), pad(" " + v36, 11)), pad(pad(v36, -8), 11))
calc p46 = not towel and 2 <= dread and brave != 46
calc s46 = if(p46, if(shake, "   '" + v46 + "'    ", "    '" + v46 + "'   "), pad(pad(v46, -8), 11))
calc p56 = not towel and 2 <= dread and brave != 56
calc s56 = if(p56, if(shake, pad(v56, -11), pad(v56 + " ", -11)), pad(pad(v56, -8), 11))
calc total = if(p21, 0, v21) + if(p31, 0, v31) + if(p41, 0, v41) + if(p51, 0, v51) + if(p22, 0, v22) + if(p32, 0, v32) + if(p42, 0, v42) + if(p52, 0, v52) + if(p23, 0, v23) + if(p33, 0, v33) + if(p43, 0, v43) + if(p53, 0, v53) + if(p24, 0, v24) + if(p34, 0, v34) + if(p54, 0, v54) + if(p25, 0, v25) + if(p35, 0, v35) + if(p45, 0, v45) + if(p55, 0, v55) + if(p26, 0, v26) + if(p36, 0, v36) + if(p46, 0, v46) + if(p56, 0, v56)
calc hid = p21 + p31 + p41 + p51 + p22 + p32 + p42 + p52 + p23 + p33 + p43 + p53 + p24 + p34 + p54 + p25 + p35 + p45 + p55 + p26 + p36 + p46 + p56
calc ref = mid("ABCDE", cx, 1) + cy
calc held = if(cx == 5 and cy == 6, v56, if(cx == 4 and cy == 6, v46, if(cx == 3 and cy == 6, v36, if(cx == 2 and cy == 6, v26, if(cx == 5 and cy == 5, v55, if(cx == 4 and cy == 5, v45, if(cx == 3 and cy == 5, v35, if(cx == 2 and cy == 5, v25, if(cx == 5 and cy == 4, v54, if(cx == 4 and cy == 4, "=???", if(cx == 3 and cy == 4, v34, if(cx == 2 and cy == 4, v24, if(cx == 5 and cy == 3, v53, if(cx == 4 and cy == 3, v43, if(cx == 3 and cy == 3, v33, if(cx == 2 and cy == 3, v23, if(cx == 5 and cy == 2, v52, if(cx == 4 and cy == 2, v42, if(cx == 3 and cy == 2, v32, if(cx == 2 and cy == 2, v22, if(cx == 5 and cy == 1, v51, if(cx == 4 and cy == 1, v41, if(cx == 3 and cy == 1, v31, if(cx == 2 and cy == 1, v21, "(a word. words are fine)"))))))))))))))))))))))))
calc mood = if(cx == 5 and cy == 6 and p56, "trembling. Has heard things.", if(cx == 4 and cy == 6 and p46, "trembling. Has heard things.", if(cx == 3 and cy == 6 and p36, "trembling. Has heard things.", if(cx == 2 and cy == 6 and p26, "trembling. Has heard things.", if(cx == 5 and cy == 5 and p55, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 5 and p45, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 3 and cy == 5 and p35, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 5 and p25, "trembling. Has heard things.", if(cx == 5 and cy == 4 and p54, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 4, if(towel, "asleep under a towel", "looking at you"), if(cx == 3 and cy == 4 and p34, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 4 and p24, "trembling. Has heard things.", if(cx == 5 and cy == 3 and p53, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 4 and cy == 3 and p43, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 3 and cy == 3 and p33, "TERRIFIED. Pressed against the far wall of its cell.", if(cx == 2 and cy == 3 and p23, "trembling. Has heard things.", if(cx == 5 and cy == 2 and p52, "trembling. Has heard things.", if(cx == 4 and cy == 2 and p42, "trembling. Has heard things.", if(cx == 3 and cy == 2 and p32, "trembling. Has heard things.", if(cx == 2 and cy == 2 and p22, "trembling. Has heard things.", if(cx == 5 and cy == 1 and p51, "None", if(cx == 4 and cy == 1 and p41, "None", if(cx == 3 and cy == 1 and p31, "None", if(cx == 2 and cy == 1 and p21, "None", "calm"))))))))))))))))))))))))
colour white on blue
head 1-2-BOO  release 3.1        HOUSEHOLD.WK1        {if(towel, "D4: COVERED", "D4: AWAKE")}
colour black on cyan
text  {ref}: {held}     mood: {mood}
colour black on grey
row 5 12 12 12 12 12
colour black on cyan
text
colour {if(cx == 1, "white on blue", "black on cyan")}
centre A
colour {if(cx == 2, "white on blue", "black on cyan")}
centre B
colour {if(cx == 3, "white on blue", "black on cyan")}
centre C
colour {if(cx == 4, "white on blue", "black on cyan")}
centre D
colour {if(cx == 5, "white on blue", "black on cyan")}
centre E
end
row 5 12 12 12 12 12
colour {if(cy == 1, "white on blue", "black on cyan")}
centre 1
colour {if(cx == 1 and cy == 1, "white on black", "black on white")}
text Rent
colour {if(cx == 2 and cy == 1, "white on black", if(p21, "bright white on magenta", "black on white"))}
text {s21}
colour {if(cx == 3 and cy == 1, "white on black", if(p31, "bright white on magenta", "black on white"))}
text {s31}
colour {if(cx == 4 and cy == 1, "white on black", if(p41, "bright white on magenta", "black on white"))}
text {s41}
colour {if(cx == 5 and cy == 1, "white on black", if(p51, "bright white on magenta", "black on white"))}
text {s51}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 1, "white on black", if(p21, "bright white on magenta", "black on white"))}
text {if(p21, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 1, "white on black", if(p31, "bright white on magenta", "black on white"))}
text {if(p31, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 1, "white on black", if(p41, "bright white on magenta", "black on white"))}
text {if(p41, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 1, "white on black", if(p51, "bright white on magenta", "black on white"))}
text {if(p51, if(shake, "      (o_o)", "     (o_o) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 2, "white on blue", "black on cyan")}
centre 2
colour {if(cx == 1 and cy == 2, "white on black", "black on white")}
text Eggs
colour {if(cx == 2 and cy == 2, "white on black", if(p22, "bright white on magenta", "black on white"))}
text {s22}
colour {if(cx == 3 and cy == 2, "white on black", if(p32, "bright white on magenta", "black on white"))}
text {s32}
colour {if(cx == 4 and cy == 2, "white on black", if(p42, "bright white on magenta", "black on white"))}
text {s42}
colour {if(cx == 5 and cy == 2, "white on black", if(p52, "bright white on magenta", "black on white"))}
text {s52}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 2, "white on black", if(p22, "bright white on magenta", "black on white"))}
text {if(p22, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 2, "white on black", if(p32, "bright white on magenta", "black on white"))}
text {if(p32, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 2, "white on black", if(p42, "bright white on magenta", "black on white"))}
text {if(p42, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 2, "white on black", if(p52, "bright white on magenta", "black on white"))}
text {if(p52, if(shake, "      (o_o)", "     (o_o) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 3, "white on blue", "black on cyan")}
centre 3
colour {if(cx == 1 and cy == 3, "white on black", "black on white")}
text Bus
colour {if(cx == 2 and cy == 3, "white on black", if(p23, "bright white on magenta", "black on white"))}
text {s23}
colour {if(cx == 3 and cy == 3, "white on black", if(p33, "bright yellow on red", "black on white"))}
text {s33}
colour {if(cx == 4 and cy == 3, "white on black", if(p43, "bright yellow on red", "black on white"))}
text {s43}
colour {if(cx == 5 and cy == 3, "white on black", if(p53, "bright yellow on red", "black on white"))}
text {s53}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 3, "white on black", if(p23, "bright white on magenta", "black on white"))}
text {if(p23, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 3, "white on black", if(p33, "bright yellow on red", "black on white"))}
text {if(p33, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(cx == 4 and cy == 3, "white on black", if(p43, "bright yellow on red", "black on white"))}
text {if(p43, if(shake, "  (°o°)    ", "   (°o°)   "), "")}
colour {if(cx == 5 and cy == 3, "white on black", if(p53, "bright yellow on red", "black on white"))}
text {if(p53, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 4, "white on blue", "black on cyan")}
centre 4
colour {if(cx == 1 and cy == 4, "white on black", "black on white")}
text Cheese
colour {if(cx == 2 and cy == 4, "white on black", if(p24, "bright white on magenta", "black on white"))}
text {s24}
colour {if(cx == 3 and cy == 4, "white on black", if(p34, "bright yellow on red", "black on white"))}
text {s34}
colour {if(towel, if(cx == 4 and cy == 4, "white on black", "white on brown"), if(shake and dread > 1, "white on red", "bright red on black"))}
centre {if(towel, "▓ towel ▓", if(cx == 4 and cy == 4, "◄ HELLO ►", "? ? ?"))}
colour {if(cx == 5 and cy == 4, "white on black", if(p54, "bright yellow on red", "black on white"))}
text {s54}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 4, "white on black", if(p24, "bright white on magenta", "black on white"))}
text {if(p24, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 4, "white on black", if(p34, "bright yellow on red", "black on white"))}
text {if(p34, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(towel, "white on brown", "bright red on black")}
centre {if(towel, "▓▓▓▓▓▓▓▓▓▓▓", if(shake and dread > 1, " ╲( - )╱ ", "  ( ◉ )  "))}
colour {if(cx == 5 and cy == 4, "white on black", if(p54, "bright yellow on red", "black on white"))}
text {if(p54, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 5, "white on blue", "black on cyan")}
centre 5
colour {if(cx == 1 and cy == 5, "white on black", "black on white")}
text Hats
colour {if(cx == 2 and cy == 5, "white on black", if(p25, "bright white on magenta", "black on white"))}
text {s25}
colour {if(cx == 3 and cy == 5, "white on black", if(p35, "bright yellow on red", "black on white"))}
text {s35}
colour {if(cx == 4 and cy == 5, "white on black", if(p45, "bright yellow on red", "black on white"))}
text {s45}
colour {if(cx == 5 and cy == 5, "white on black", if(p55, "bright yellow on red", "black on white"))}
text {s55}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 5, "white on black", if(p25, "bright white on magenta", "black on white"))}
text {if(p25, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 5, "white on black", if(p35, "bright yellow on red", "black on white"))}
text {if(p35, if(shake, "(°o°)      ", " (°o°)     "), "")}
colour {if(cx == 4 and cy == 5, "white on black", if(p45, "bright yellow on red", "black on white"))}
text {if(p45, if(shake, "  (°o°)    ", "   (°o°)   "), "")}
colour {if(cx == 5 and cy == 5, "white on black", if(p55, "bright yellow on red", "black on white"))}
text {if(p55, if(shake, "      (°o°)", "     (°o°) "), "")}
end
row 5 12 12 12 12 12
colour {if(cy == 6, "white on blue", "black on cyan")}
centre 6
colour {if(cx == 1 and cy == 6, "white on black", "black on white")}
text Biscuits
colour {if(cx == 2 and cy == 6, "white on black", if(p26, "bright white on magenta", "black on white"))}
text {s26}
colour {if(cx == 3 and cy == 6, "white on black", if(p36, "bright white on magenta", "black on white"))}
text {s36}
colour {if(cx == 4 and cy == 6, "white on black", if(p46, "bright white on magenta", "black on white"))}
text {s46}
colour {if(cx == 5 and cy == 6, "white on black", if(p56, "bright white on magenta", "black on white"))}
text {s56}
end
row 5 12 12 12 12 12
colour black on cyan
text
colour black on white
text
colour {if(cx == 2 and cy == 6, "white on black", if(p26, "bright white on magenta", "black on white"))}
text {if(p26, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 3 and cy == 6, "white on black", if(p36, "bright white on magenta", "black on white"))}
text {if(p36, if(shake, "(o_o)      ", " (o_o)     "), "")}
colour {if(cx == 4 and cy == 6, "white on black", if(p46, "bright white on magenta", "black on white"))}
text {if(p46, if(shake, "  (o_o)    ", "   (o_o)   "), "")}
colour {if(cx == 5 and cy == 6, "white on black", if(p56, "bright white on magenta", "black on white"))}
text {if(p56, if(shake, "      (o_o)", "     (o_o) "), "")}
end
colour black on white
text  SUM(B1:E6) = {total}      {if(hid, "(" + hid + " numbers declined to be counted)", "(all numbers present and accounted for)")}
colour black on grey
line
text {note}
colour black on white
text  > {if(new > 0, new, "")}_   {if(new == 0, "(type digits, then SPACE)", "(SPACE to commit " + new + " to " + ref + ")")}
colour white on blue
button {if(towel, "Lift the towel", "Tea towel on D4")} : do towelit
button Comfort : do comfort
button Delete D4 : do delete
colour black on grey
foot Arrows move. Digits type. SPACE commits. Do not look at D4.
do enter : do set if new > 0
do set : note = "D4 has no value. D4 has intentions." if cx == 4 and cy == 4; note = "Column A is words. Words cannot be harmed." if cx == 1; note = ref + " accepts " + new + ". Quietly, so as not to be heard." if cx > 1 and not (cx == 4 and cy == 4); v21 = floor(new) if cx == 2 and cy == 1; v31 = floor(new) if cx == 3 and cy == 1; v41 = floor(new) if cx == 4 and cy == 1; v51 = floor(new) if cx == 5 and cy == 1; v22 = floor(new) if cx == 2 and cy == 2; v32 = floor(new) if cx == 3 and cy == 2; v42 = floor(new) if cx == 4 and cy == 2; v52 = floor(new) if cx == 5 and cy == 2; v23 = floor(new) if cx == 2 and cy == 3; v33 = floor(new) if cx == 3 and cy == 3; v43 = floor(new) if cx == 4 and cy == 3; v53 = floor(new) if cx == 5 and cy == 3; v24 = floor(new) if cx == 2 and cy == 4; v34 = floor(new) if cx == 3 and cy == 4; v54 = floor(new) if cx == 5 and cy == 4; v25 = floor(new) if cx == 2 and cy == 5; v35 = floor(new) if cx == 3 and cy == 5; v45 = floor(new) if cx == 4 and cy == 5; v55 = floor(new) if cx == 5 and cy == 5; v26 = floor(new) if cx == 2 and cy == 6; v36 = floor(new) if cx == 3 and cy == 6; v46 = floor(new) if cx == 4 and cy == 6; v56 = floor(new) if cx == 5 and cy == 6; new = 0
do towelit : towel = 1 - towel; note = if(towel, "Towel on. D4 thinks it is night. All numbers return and deny everything.", "Towel off. D4 noticed who did that.")
do comfort : brave = cx * 10 + cy; note = "You tell " + ref + " it is a very good number. It believes you for 8 seconds."; after 8 brave = 0
do delete : dels = dels + 1; dread = min(2, dread + 1); note = if(dels == 1, "Press DEL again to confirm. D4 is reading this.", if(dels == 2, "D4 has deleted the word 'Delete' from its own file. Fear radius: 2.", "D4: =NO()"))
every 0.4 if not towel : shake = 1 - shake
every 25 if not towel and dread < 2 : dread = 2; note = "D4 has grown. More numbers have noticed."
key up : cy = max(1, cy - 1)
key down : cy = min(6, cy + 1)
key left : cx = max(1, cx - 1)
key right : cx = min(5, cx + 1)
key 0 : new = new * 10 + 0 if new < 1000
key 1 : new = new * 10 + 1 if new < 1000
key 2 : new = new * 10 + 2 if new < 1000
key 3 : new = new * 10 + 3 if new < 1000
key 4 : new = new * 10 + 4 if new < 1000
key 5 : new = new * 10 + 5 if new < 1000
key 6 : new = new * 10 + 6 if new < 1000
key 7 : new = new * 10 + 7 if new < 1000
key 8 : new = new * 10 + 8 if new < 1000
key 9 : new = new * 10 + 9 if new < 1000
key space : do enter
