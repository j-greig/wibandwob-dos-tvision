app Shy ghosts
about Five crumbs in a dark garden with two apologetic ghosts
size 44
colours grey on black
let crumbs = 0
head Crumbs {crumbs} of 5
map yard
########################################
#............#.........................#
#............#.....c...................#
#...@cc......#...............G.........#
#......................................#
#........#######......########.........#
#......................................#
#......................#.......c.......#
#................G.....#...............#
#........c.............#...............#
#......................................#
########################################
end
tile # green on black "▓"
tile . dark grey on black
tile c bright yellow "•" take : crumbs = crumbs + 1
tile G white "Ö" wander 0.6 : say "Sorry"
when see(yard, x(yard) + 1, y(yard)) == "G" or see(yard, x(yard) - 1, y(yard)) == "G" or see(yard, x(yard), y(yard) + 1) == "G" or see(yard, x(yard), y(yard) - 1) == "G" : say "Sorry"
foot Arrows walk
