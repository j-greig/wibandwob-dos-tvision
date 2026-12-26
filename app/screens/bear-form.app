app Bear application
about An application form to be a bear
size 56
colours white on magenta
ground ░ bright magenta on magenta
let who = ""
let weight = ""
let fish = 0
let kind = "Brown"
head MINISTRY OF BEARS ~ Form B-1
gap
box Application to be a bear
colour black on yellow
field who Name
field weight Weight
colour
check fish I like fish
gap
text What sort of bear
choice kind "Brown", "Polar", "Other"
gap
button Apply : say "Bears have names" if who == ""; say "Welcome, {who}" if who != ""
end
gap
foot ʕ•ᴥ•ʔ  no honey past this point
