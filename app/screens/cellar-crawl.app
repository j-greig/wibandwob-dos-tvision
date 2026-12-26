app cellar-crawl
about Three cellars, two rats, one hat.
colours grey on black
ground black
let health = 10
colour bright yellow
head THE CELLARS UNDER THE HATSHOP
colour bright red
text Health {health}
meter health of 15
colour
map cellar
####################################
#..........#...........#...........#
#..........#...........#.....r.....#
#...@P.................#...........#
#..........#...........#...........#
#..........#......................s#
#..........#...........#...........#
####################################
end
tile # brown on black "▓" solid
tile . dark grey on black "·"
tile @ bright yellow "☻"
tile P bright magenta "P" take : health = health + 5
tile r bright red "r" chase 0.6 : swap cellar "r" "." if by == "@"; health = health - 1 if by != "@"
tile s bright red "r" chase 0.8 : swap cellar "s" "." if by == "@"; health = health - 1 if by != "@"
foot arrows walk   bump a rat to squash it   P is good for you
when health <= 0 : say "The rats have your hat"; reset cellar; health = 10
