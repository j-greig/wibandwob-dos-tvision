app Harbour launcher
about A program launcher for a boat club, 1991
size 72
colours white on blue
ground ░ green on bright green
list boats = "Kipper", "Old Susan", "Two Left Oars", "Dave"
head HARBOUR MENU
gap
row 24 *
colour yellow on blue
box Boats
show boats 4
end
colour white on blue
box About
text {chosen(boats)}
line
if chosen(boats) == "Kipper"
text smells the way you would hope
end
if chosen(boats) == "Old Susan"
text leaks on Tuesdays
end
if chosen(boats) == "Two Left Oars"
text goes round in circles, proudly
end
if chosen(boats) == "Dave"
text not a boat
end
end
end
gap
foot Arrows choose a vessel ~ Harbour Sailing Club 1991
