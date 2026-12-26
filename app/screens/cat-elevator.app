app cat-elevator
about Get the cat into the lift. The cat does not want to.
size 84
colours white on black
let fish = 0
let open = 0
let tries = 0
let won = 0
let caught = 0
let t = 0
let list diary = "You are @. The cat is C.", "Red button calls the lift.", "The cat flees you. It likes sardines more."
row 58 *
colour white on black
map lobby
######################################################
#.....................##LLLLLLL##....................#
#..p..............p...##LLLLLLL##...p.............p..#
#.....................##LLLLLLL##....................#
#.....................##LLLLLLL##....................#
#....ssssss..........B##DDDDDDD##....................#
#....ssssss.............................ddddddddd....#
#....................................................#
#....................................................#
#.............C......................................#
#....................................................#
#.............p......................................#
#......................................p.............#
#.......ttt.......................................p..#
#...................rrrrrrrrrrrrrr...................#
#...................rrrrrrrrrrrrrr...................#
#...................rrrrrrrrrrrrrr...................#
#....................................................#
#..........................@.........................#
#..p..............................................S..#
#....................................................#
######################################################
end
colour bright white on blue
box - CAT LIFT -
colour bright yellow on blue
text Lift doors: {if(open, "OPEN", "SHUT")}
text Sardine: {if(caught, "being eaten", if(fish, "in your pocket", "bottom right ≈"))}
text Attempts: {tries}
gap
colour bright white on blue
if won
colour black on bright green
art centre
                 
  ╔═════╦═════╗   
  ║  /\_║_/\  ║   
  ║ ( ò ║ ó ) ║   
  ║  > ^║^ <  ║   
  ╚═════╩═════╝   
                 
end
colour black on bright green
centre THE CAT IS GOING UP.
centre It wanted ground.
else
if caught
colour black on bright yellow
centre SHUT THE DOORS
centre sardine left: {t}
meter t of 15
else
art centre
  /\_/\  
 ( -.- ) 
  > ^ <  
end
centre {if(tries == 0, "Cat: no.", if(tries == 1, "Cat: still no.", "Cat: absolutely no."))}
end
end
colour bright white on blue
line
feed diary 6
gap
button Start over : restart
end
end
foot Arrows walk. Walk into things to use them.
tile # yellow on brown "▓" solid
tile . dark grey on black "·"
tile s bright white on magenta "▄" solid
tile d bright yellow on brown "═" solid
tile p bright green on black "♣" solid
tile r bright red on red "░" any : won = won
tile t black on cyan "╥" solid
tile @ bright white on blue "☻"
tile C bright yellow on black "C" flee 0.45
tile c bright yellow on brown "c" solid : do nudge
tile L dark grey on brown "░" any : do car if by == "C" or by == "k"
tile D white on dark grey "║" solid : add diary "The doors are shut. Red button."
tile B bright white on red "●" solid : do button
tile S bright cyan on black "≈" take : fish = 1; swap lobby "C" "k"; add diary "SARDINE. The cat now loves you. Walk into the lift."
tile k bright yellow on black "C" chase 0.55 : do ate
do button : do slam if caught and open; do toggle if not caught and not won
do toggle : open = 1 - open; swap lobby "D" "o" if open; swap lobby "o" "D" if not open; add diary if(open, "DING. Doors open.", "Doors shut. Nobody inside matters.")
tile o dark grey on brown " " any : won = won
do slam : open = 0; swap lobby "o" "D"; won = 1; caught = 0; ring; say "The doors close. The cat looks at you through the gap for the whole of the journey."
do car : do stay if fish and not caught and not won; do leave if not fish and not caught
do stay : caught = 1; fish = 0; t = 15; tries = tries + 1; swap lobby "k" "c"; add diary "The cat is eating in the lift. Slip past. Press the button. NOW."
do leave : tries = tries + 1; do out; add diary if(tries == 1, "It came in to prove it could leave. It left.", if(tries == 2, "It looked at the ceiling and left. No fish, no deal.", "It is not a lift cat. It is a sardine cat."))
do ate : fish = 0; swap lobby "k" "C"; do fresh; add diary "The cat caught you and ate the sardine right there. In the lobby."
do fresh : make lobby "S" 51 20
do out : place lobby "C" 10 12 if tries % 2 == 1; place lobby "C" 45 12 if tries % 2 == 0
do nudge : add diary "Do not nudge an eating cat."
every 1 if caught : t = t - 1; do bored if t <= 0
do bored : caught = 0; swap lobby "c" "C"; do out; do fresh; add diary "Sardine finished. Cat leaves. There is another one."
