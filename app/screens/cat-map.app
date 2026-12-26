app Cat map
about Where is the cat
size 62
colours green
list rooms = "Kitchen", "Hall", "Attic", "Bed"
list seen = "Kitchen"
let r = 1
let room = "Kitchen"
start : clear seen; add seen "Kitchen"
every 1 : r = (r - 1 + random(1, 3)) % 4 + 1; room = item(rooms, r); place house "C" 8 4 if r == 1; place house "C" 22 4 if r == 2; place house "C" 8 9 if r == 3; place house "C" 22 9 if r == 4; add seen room; limit seen 11
head WHERE IS THE CAT
row 32 *
box The house
map house
##############################
#.............#..............#
#............................#
#......C......#..............#
#.............#..............#
#######.##############.#######
#.............#..............#
#.............#..............#
#............................#
#.............#..............#
##############################
end
text The cat is in the {room}
end
box Log
show seen 11
end
end
tile # bright green on black "█"
tile . green on black
tile C bright yellow "C"
sign house 4 2 Kitchen
sign house 20 2 Hall
sign house 5 7 Attic
sign house 21 7 Bed
foot newest at the bottom
