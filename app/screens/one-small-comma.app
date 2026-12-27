app One small comma
from visitor
about Push a comma into a sentence and save somebody. Three rooms.
size 80
colours white on black
let room = 1
let moves = 0
calc in1 = on(eat, ",", "_")
calc in2 = on(cats, ",", "_")
calc in3 = on(says, ",", "_")
calc done = if(room == 1, in1, if(room == 2, in2, if(room == 3, in3 == 2, 0)))
colour black on yellow
head ONE SMALL COMMA  ·  room {min(room, 3)} of 3  ·  {plural(moves, "step")}
colour
if room == 1
row 24 * 24
colour {if(done, "bright magenta", "bright magenta")}
art centre
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    {if(done, "o", "▽")}    │
└────┬────┘
 {if(done, "    │    ", "╙╨╜ │    ")}
 {if(done, "   ╱│╲   ", " ║ ╱│╲   ")}
end
colour white
box
gap
colour bright cyan
centre {if(done, "LET'S EAT, WOB", "LET'S EAT WOB")}
colour white
gap
if done
centre Wib: i only meant lunch.
gap
centre Wob: Punctuation. The lightest armour there is.
else
centre Wib: i'm just reading what it says.
gap
centre Wob: There is a comma missing and I would like it back.
end
end
colour yellow
art centre
┌─┐     ┌─┐
│{if(done, "○", "◉")}│     │{if(done, "◕", "◉")}│
│ └─────┘ │
│    {if(done, "‿", "□")}    │
└────┬────┘
     │     
    ╱│╲    
end
end
colour
map eat
##############################################################
#.........................#..................................#
#...@.....................#..................................#
#.........................#...............,..................#
#............................................................#
#..............oooooooooooooooooooooo_ooooooooo..............#
#............................................................#
##############################################################
end
sign eat 18 6 L E T ' S
sign eat 31 6 E A T
sign eat 41 6 W O B
end
if room == 2
row 24 * 24
colour bright green
art centre
┌───────┐
│       │
│ {if(done, "     ", "N O  ")} │
│ {if(done, "     ", "CATS ")} │
│      {if(done, "/", "•")}│
│       │
└───────┘
end
colour white
box
gap
colour bright cyan
centre {if(done, "NO, CATS PLEASE", "NO CATS PLEASE")}
colour white
gap
if done
centre Wob: Eleven have come in. I counted the tails.
gap
centre Scramble: this is what the sign always said.
else
centre Wib: she's been out there since tuesday.
gap
centre Scramble: i can read. i am waiting for better writing.
end
end
colour grey
art centre
 /\_/\  {if(done, "/\_/\ ", "     ")}
( {if(done, "^.^", "-.-")} ){if(done, "( o.o )", "       ")}
 > {if(done, "~", "^")} < {if(done, " > ^ <", "      ")}
{if(done, " /\_/\  /\_/\ ", "             ")}
{if(done, "( o.o )( -.- )", "              ")}
{if(done, " > ^ <  > ^ <", "             ")}
end
end
colour
map cats
##############################################################
#............................................................#
#...@.................................#......................#
#..........................,..........#......................#
#............................................................#
#.............ooooooo_oooooooooooooooooooooooooo.............#
#............................................................#
##############################################################
end
sign cats 17 6 N O
sign cats 25 6 C A T S
sign cats 36 6 P L E A S E
end
if room == 3
row 24 * 24
colour bright magenta
art centre
╭─┐     ╭─┐
│{if(done, "◉", "◕")}│     │{if(done, "◉", "○")}│
│ └─────┘ │
│    {if(done, "□", "‿")}    │
└────┬────┘
     │     
    ╱│╲    
end
colour white
box
gap
colour bright cyan
centre {if(in3 == 2, "WIB, SAYS WOB, IS WRONG", if(in3 == 1, "WIB SAYS WOB IS, WRONG?", "WIB SAYS WOB IS WRONG"))}
colour white
gap
if done
centre Wob: I do say that.
gap
centre Wib: put them BACK.
else
centre Wib: i do say that.
gap
centre Wob: Two commas and this is a different evening.
end
end
colour yellow
art centre
┌─┐     ┌─┐
│{if(done, "◠", "○")}│     │{if(done, "◠", "◕")}│
│ └─────┘ │
│    {if(done, "‿", "─")}    │
└────┬────┘
     │     
    ╱│╲    
end
end
colour
map says
##############################################################
#.............................#..............................#
#...@.........................#..............................#
#...................,............,...........................#
#............................................................#
#....ooooooooo_oooooooooooooooooooo_oooooooooooooooooooo.....#
#............................................................#
##############################################################
end
sign says 8 6 W I B
sign says 18 6 S A Y S
sign says 29 6 W O B
sign says 39 6 I S
sign says 46 6 W R O N G
end
if room > 3
gap
colour bright cyan
centre EATS, SHOOTS, AND IS HOME BY SIX.
colour
gap
art centre
╭─┐     ╭─┐    ┌─┐     ┌─┐
│◕│     │○│    │○│     │◕│
│ └─────┘ │    │ └─────┘ │
│    ▽    │ ,  │    ‿    │
└────┬────┘    └────┬────┘
end
gap
centre The comma lives with us now. It has a small bowl.
end
gap
if room > 3
row * 20 *
text
button Again : restart
text
end
else
row * 26 22 *
text
if done
colour black on bright green
button Next room : do next
colour
else
text Push the , into the gap
end
button Put it back : do again
text
end
end
foot arrows walk · walk into the , to push it · r puts it back · Enter: next
tile # dark grey on black "▒"
tile . dark grey on black "·"
tile o black on bright cyan solid " "
tile _ bright yellow on red "▼" any
tile , black on bright yellow push ","
tile @ black on white "☻"
key r : do again
key enter : do next if done
key right : walk right; moves = moves + 1
key left : walk left; moves = moves + 1
key up : walk up; moves = moves + 1
key down : walk down; moves = moves + 1
do again : reset eat if room == 1; reset cats if room == 2; reset says if room == 3
do next : room = room + 1
