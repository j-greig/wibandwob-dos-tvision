app two-panes
about A file mover in the manner of 1990.
size full
colours cyan on blue
let list pantry = "jam.txt", "eel.doc", "hope.bak"
let list bin = "crumbs.txt"
menu File
item Move F6 : add bin chosen(pantry) if count(pantry) > 0; drop pantry if count(pantry) > 0
end
menu Help
item Keys : say "F6 moves the chosen file of PANTRY to BIN"
item About : say "Larder Commander 1.0 (1990). Eat at your own risk."
end
colour black on cyan
head ≡ LARDER COMMANDER ≡
colour
row
box PANTRY
show pantry 14
line
text {plural(count(pantry), "file")}
end
box BIN
show bin 14
line
text {plural(count(bin), "file")}
end
end
colour yellow
text C:\KITCHEN>_
colour black on cyan
foot F1 Help   F6 Move   ↑↓ Choose
colour
key f6 : add bin chosen(pantry) if count(pantry) > 0; drop pantry if count(pantry) > 0
key f1 : say "F6 moves the chosen file of PANTRY to BIN"
