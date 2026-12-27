// Written by app/land/embed.py. Do not edit.
#include <string>
#include <utility>
#include <vector>
namespace land {
extern const char* const kStuffText;
const char* const kStuffText =
    R"~~~(# What blocks are made of. One line each; add a line to add a stuff, then run embed.py.
#   name  letter  top  side  marks on top  marks on the side  extras
# Marks are characters scattered over the face (one in three cells); _ is an empty one.
# extras: lip (the top's colour hangs over the side)  glow (lit from within)  leaf (sways in the light)
earth    e  #86603F #7A5536  :.__   ▒:__
grass    g  #5DA130 #86603F  "',._  ▒:__   lip
moss     m  #7FA83C #5C7A34  ,.'_   :,__   lip
stone    s  #9A9A94 #7E7E7C  ._     ░_▒_
dark     d  #55565E #45464E  ._     ░_
sand     y  #E3D59A #CDBB80  .__    .:__
trunk    t  #7A5532 #6B4A2B  o      ║│
leaf     l  #4C8F30 #3A7428  &%_♣   ♣&%_   leaf
blossom  b  #F29AB8 #D9779C  *o_%   %*o_   leaf
rust     r  #D8763A #B85A2A  %&_*   &%*_   leaf
snow     w  #F4F4F0 #D5DCE6  .___   .___
snowy    n  #F4F4F0 #86603F  .___   ▒:__   lip
ice      i  #BFE4F0 #8FC4DC  /__    /_│_
plank    p  #C49358 #A67642  ==_    ─_
brick    k  #C45A48 #A84638  _      ─┴┬_
roof     f  #C8483C #A83830  ^_     ^v_
wall     h  #EADFC8 #D6C8AC  _      ._._
glass    a  #9FD8E8 #7FC0D8  _      ╱__
lit      j  #FFE27A #FFD452  _      _      glow
pink     q  #FF5FB0 #E84898  ~_     ~_
yellow   u  #FFE13A #E8C420  +_     +_
sea      ~  #3F78CC #3568B8  ~_     ~_
void     .  #0C1020 #0C1020  _      _
)~~~";
extern const char* const kLettersText;
const char* const kLettersText =
    R"~~~(A .#. #.# ### #.# #.#
B ##. #.# ##. #.# ##.
C .## #.. #.. #.. .##
D ##. #.# #.# #.# ##.
E ### #.. ##. #.. ###
F ### #.. ##. #.. #..
G .### #... #.## #..# .###
H #.# #.# ### #.# #.#
I # # # # #
J ..# ..# ..# #.# .#.
K #..# #.#. ##.. #.#. #..#
L #.. #.. #.. #.. ###
M #...# ##.## #.#.# #...# #...#
N #..# ##.# #.## #..# #..#
O .##. #..# #..# #..# .##.
P ##. #.# ##. #.. #..
Q .##. #..# #..# #.#. .#.#
R ##. #.# ##. #.# #.#
S .## #.. .#. ..# ##.
T ### .#. .#. .#. .#.
U #.# #.# #.# #.# ###
V #.# #.# #.# #.# .#.
W #...# #...# #.#.# ##.## #...#
X #.# #.# .#. #.# #.#
Y #.# #.# .#. .#. .#.
Z ### ..# .#. #.. ###
0 ### #.# #.# #.# ###
1 .# ## .# .# .#
2 ##. ..# .#. #.. ###
3 ### ..# .## ..# ###
4 #.# #.# ### ..# ..#
5 ### #.. ##. ..# ##.
6 .## #.. ### #.# ###
7 ### ..# .#. .#. .#.
8 ### #.# ### #.# ###
9 ### #.# ### ..# ##.
! # # # . #
? ##. ..# .#. ... .#.
& .#.. #.#. .#.# #.#. .#.#
. . . . . #
' # # . . .
- ... ... ### ... ...
)~~~";
extern const char* const kPiecesText;
const char* const kPiecesText =
    R"~~~(piece post front 1
t
t
t

piece lamp front 1
j
t
t
t

piece fence front 1
t.t
ttt
t.t

piece gate front 1
kkkkkkk
k.....k
k.....k
k.....k
k.....k
k.....k

piece arch front 2
.sssss.
sssssss
ss...ss
s.....s
s.....s
s.....s
s.....s

piece door front 1
ttt
t.t
t.t
t.t

piece house layers
hhhhhhh
hpppppha
hpppppha
hppppph
hhhtthh
-
hhhhhhh
h.....h
h.....h
h.....h
hahtthh
-
hhhhhhh
h.....h
h.....h
h.....h
hahhhhh
-
fffffff
fffffff
fffffff
fffffff
fffffff
-
.fffff.
.fffff.
.fffff.
-
.fffff.

piece boat layers
.ppppp.
ppppppp
.ppppp.
-
.p...p.
p.....p
.p...p.
-
.......
...t...
.......
-
.......
...t...
.......
-
.......
...www.
.......
-
.......
...wwww
.......
-
.......
...www.
.......
-
.......
...ww..
.......

piece slab layers
gggggg
gggggg
gggggg
gggggg

piece islet layers
...e...
..eee..
...e...
-
.eeeee.
.eeeee.
.eeeee.
-
.ggggg.
ggggggg
ggggggg
.ggggg.

# the ropes are on the north side only, so nobody in it is hidden from the south
piece basket layers
.ppppp.
.ppppp.
.ppppp.
-
.t...t.
.......
.......
-
.t...t.
.......
.......
-
.t...t.
.......
.......
-
.t...t.
.......
.......
-
...
.q.
...
-
.qqq.
qqqqq
qqqqq
qqqqq
.qqq.
-
..uuu..
.uuuuu.
uuuuuuu
uuuuuuu
uuuuuuu
.uuuuu.
..uuu..
-
..qqq..
.qqqqq.
qqqqqqq
qqqqqqq
qqqqqqq
.qqqqq.
..qqq..
-
..uuu..
.uuuuu.
uuuuuuu
uuuuuuu
uuuuuuu
.uuuuu.
..uuu..
-
.qqq.
qqqqq
qqqqq
qqqqq
.qqq.
-
uuu
uuu
uuu

piece bench front 1
ppppp
s...s
# Pieces are drawn. Two ways:
#   layers   one drawing for each level, lowest first, seen from above; a line with - starts the next level.
#            The bottom row of a drawing is the side nearest the south.
#   front N  one drawing seen from the front, N blocks thick.
# A letter is a stuff (stuff.txt); a space or a dot is air. A piece stands on its middle.

piece tree layers
t
-
t
-
t
-
.lll.
lllll
lltll
lllll
.lll.
-
.lll.
lllll
lllll
lllll
.lll.
-
.l.
lll
.l.

piece sapling layers
t
-
t
-
.l.
lll
.l.
-
l

piece pine layers
t
-
t
-
..l..
.lll.
lltll
.lll.
..l..
-
.l.
ltl
.l.
-
..l..
.lll.
lltll
.lll.
..l..
-
.l.
ltl
.l.
-
t
-
l

piece blossom layers
t
-
t
-
t
-
.bbb.
bbbbb
bbtbb
bbbbb
.bbb.
-
.bb..
bbbbb
bbbbb
.bbbb
..bb.
-
.b.
bbb
.b.

piece autumn layers
t
-
t
-
.rr..
rrrrr
rrtrr
.rrrr
..rr.
-
.rrr.
rrrrr
rrrrr
.rrr.
-
.r.
rrr
.r.

piece bush layers
.l.
lll
.l.
-
l

piece rock layers
.ss.
ssss
sss.
-
ss
s.

piece stack layers
.sss.
sssss
sssss
.sss.
-
.sss
ssss
.ss.
-
.ss
sss
-
.sss
ssss
.ss.
-
ss
)~~~";
extern const char* const kCardsText;
const char* const kCardsText =
    R"~~~(# Cards are drawings that stand in the world and always face us. Small sizes first: the one that fits the distance is shown.
#   card NAME  colour  tall (blocks)  extras
#   size N         the next N rows are the drawing. % is the mouth, ◕ blinks. For a being, the head ends at the row with ┬.
#   step / other   what the last rows of that size become as it walks;   sit   when it sits
# extras: solid (filled to its outline, no legs)   full (with solid: a row is filled from its first mark to its last, as for a disc)   ega=#RRGGBB (its colour when there are only 16)

card wib #FF46A0 3.4 ega=#FF55FF
size 1
▪
size 1
◕○
size 2
◕%○
╱┴╲
size 4
╭┐ ┌┐
│◕%○│
└─┬─┘
╱ │ ╲
step
╱ │╲
other
 ╱│ ╲
sit
╱─┴─╲
size 6
╭─╮ ╭─╮
│◕└─┘○│
│  %  │
└──┬──┘
  ╱│╲
 ╱ │ ╲
step
  ╱│╲
 ╱ │  ╲
other
  ╱│╲
╱  │ ╲
sit
   │
╱──┴──╲
size 9
╭─┐     ╭─┐
│◕│     │○│
│ └─────┘ │
│    %    │
└────┬────┘
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
step
     │
    ╱│╲
   ╱ │  ╲
  ╱  │   ╲
other
     │
    ╱│╲
  ╱  │ ╲
 ╱   │  ╲
sit
     │
     │
     │
╱────┴────╲
size 14
╭─┐     ╭─┐
│◕│     │○│
│ │     │ │
│ └─────┘ │
│         │
│    %    │
└────┬────┘
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
 ╱   │   ╲
╱    │    ╲
step
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
 ╱   │    ╲
╱    │
other
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
╱    │   ╲
     │    ╲
sit
     │
     │
     │
     │
     │
     │
╱────┴────╲

card wob #FFDD00 3.4 ega=#FFFF55
size 1
▪
size 1
○◕
size 2
○%◕
╱┴╲
size 4
┌┐ ┌┐
│○%◕│
└─┬─┘
╱ │ ╲
step
╱ │╲
other
 ╱│ ╲
sit
╱─┴─╲
size 6
┌─┐ ┌─┐
│○└─┘◕│
│  %  │
└──┬──┘
  ╱│╲
 ╱ │ ╲
step
  ╱│╲
 ╱ │  ╲
other
  ╱│╲
╱  │ ╲
sit
   │
╱──┴──╲
size 9
┌─┐     ┌─┐
│○│     │◕│
│ └─────┘ │
│    %    │
└────┬────┘
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
step
     │
    ╱│╲
   ╱ │  ╲
  ╱  │   ╲
other
     │
    ╱│╲
  ╱  │ ╲
 ╱   │  ╲
sit
     │
     │
     │
╱────┴────╲
size 14
┌─┐     ┌─┐
│○│     │◕│
│ │     │ │
│ └─────┘ │
│         │
│    %    │
└────┬────┘
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
 ╱   │   ╲
╱    │    ╲
step
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
 ╱   │    ╲
╱    │
other
     │
     │
    ╱│╲
   ╱ │ ╲
  ╱  │  ╲
╱    │   ╲
     │    ╲
sit
     │
     │
     │
     │
     │
     │
╱────┴────╲

card scramble #F2E6CF 1.3 solid ega=#FFFFFF
size 1
^^
size 1
ᐠﻌᐟ
size 2
/ᐠ｡ﻌ｡ᐟ\
(_____)~
size 3
 /ᐠ｡ﻌ｡ᐟ\
(       )~
 ‾‾   ‾‾

card conecat #F2E6CF 1.3 ega=#FFFFFF
size 1
\ﻌ/
size 2
\ᐠ｡ﻌ｡ᐟ/
(_____)~
size 3
╲ᐠ｡ ﻌ ｡ᐟ╱
(╲_____╱)~
 ‾‾   ‾‾

card tower #D8CFB8 6.5 solid flag
size 1
▲
size 2
⌐
█
size 4
 ⌐W
▟█▙
 █
 █
size 8
  |WW
 _|_
|;|;|
 \:/
 |:|
 |:|
 |:|
 |_|
size 14
      |WWW
      |
  _  _|_  __
 |;|_|;|_|;||
  \ .    .//
   \ .  ://
    |  :||
    |. :||
    |: :||
    |, :||
    |   ||
    |. :||
    |:  ||
    |___|/
# Things that stand in the world. The big sizes are our own drawings from the brand kit, copied, never redrawn;
# the small ones are those, seen from further off.
# more extras: foot=#RRGGBB:PART (the lowest PART of it in another colour)   flag (W flies)   glow (o is lit at dusk)

card tree #3F8A34 6.5 solid foot=#7A5532:.2
size 1
♠
size 2
▲
│
size 4
 *
/◕\
/|\
 |
size 7
  *
 /|\
/◕|◕\
 /|\
//|\\
/|||\
  |
size 12
   *
  /|\
 /◕|◕\
///|\\\
 /|||\
//|||\\
 /|||\
//|||\\
 /|||\
//|||\\
  |||
  |||
size 18
   *
  /|\
 /◕|◕\
///|\\\
 /|||\
 /|||\
//|||\\
 /|||\
//|||\\
 /|||\
//|||\\
 /|||\
//|||\\
 /|||\
//|||\\
  |||
  |||
  |||

card pine #2F6E46 6 solid foot=#6B4A2B:.2
size 1
▴
size 2
▲
│
size 4
 *
/|\
/|\
 |
size 7
  *
 /|\
//|\\
 /|\
//|\\
/|||\
  |
size 12
   *
  /|\
 //|\\
///|\\\
 /|||\
//|||\\
 /|||\
//|||\\
 /|||\
//|||\\
  |||
  |||

card blossom #F29AB8 5 solid foot=#7A5532:.34
size 1
♣
size 2
❀
│
size 4
.*.
(*)
`*'
 |
size 7
  .**.
 (*  *)
( * ** )
 (**  )
  `**'
   ||
   ||
size 11
    .-*-.
  .(  * *).
 ( *  *   *)
(  * *  *   )
( *   ** * *)
 (  *   *  )
  `-(* *)-'
     ||/
     ||
     ||
    /||\

card autumn #D8763A 5 solid foot=#7A5532:.34
size 1
♣
size 2
♣
│
size 4
.&.
(&)
`&'
 |
size 7
  .&%.
 (%  &)
( & %& )
 (%&  )
  `&%'
   ||
   ||
size 11
    .-&-.
  .(  % &).
 ( &  %   %)
(  % &  &   )
( &   %& % &)
 (  %   &  )
  `-(& %)-'
     ||/
     ||
     ||
    /||\

card sapling #6CB83C 2.2
size 1
,
size 2
\|/
 |
size 4
\ | /
 \|/
  |/
  |

card bush #4C8F30 1.6 solid
size 1
▄
size 2
.♣.
(♣)
size 3
 .-~-.
( ♣ ♣ )
(♣  ♣♣)

card flower #FF6FB5 2.6
size 1
*
size 2
@
|
size 4
 _@_
(_*_)
 \|/
  |
size 9
  _ _
 (_\_)
(__<_{⚙
 (_/_)
|\ |
 \\| /|
  \|//
   |/
   |

card rock #9A9A94 1.6 solid
size 1
▄
size 2
 _
(_)
size 3
  .--.
 /  . \
(__.___)

card lamp #4A3A2C 4 solid glow
size 1
o
size 2
o
|
size 4
[o]
 |
 |
 |
size 7
 .-.
|ooo|
 `-'
  |
  |
  |
 _|_

card bench #B98A54 1.7
size 1
▬
size 2
┬──┬
│  │
size 3
┌─────┐
╞═════╡
│     │

# a long one, with room for whoever comes
card longbench #B98A54 1.9 solid
size 1
▬▬▬▬
size 2
┬───────────┬
│           │
size 3
┌─────────────────────┐
╞═════════════════════╡
│                     │
size 5
┌─────────────────────────────────────────┐
│                                         │
╞═════════════════════════════════════════╡
│                                         │
╧                                         ╧
size 7
┌─────────────────────────────────────────────────────────────┐
│                                                             │
╞═════════════════════════════════════════════════════════════╡
│                                                             │
╞═════════════════════════════════════════════════════════════╡
│                                                             │
╧                                                             ╧

card house #D8B48C 5.5 solid
size 1
⌂
size 2
/^\
|o|
size 5
  /^^\
 /____\
 |o  o|
 | [] |
 |_[]_|
size 9
     __[]__
    /      \
   / ^ ^ ^ ^\
  /___________\
  | .-.   .-. |
  | |o|   |o| |
  | `-'.-.`-' |
  |    | |    |
  |____|_|____|

card wibhouse #D8CFB8 9 solid
size 1
■
size 3
|;|;|
|WIB|
|___|
size 7
  _ _ _ _
_/_ _ _ _/|
|;|;|;|;|;|
|  ╭╮╭╮  ||
|  ╰╯╰╯  ||
|  WIB   |/
+––––––––+
size 12
    ___ ___ ___
    |;|_|;|_|;|
_╱_ ___ ___ __╱|
|;|_|;|_|;|_| ||
|  ╭─╮ ╭╮ ╭╮ | |
|  ╰╮╰─╯│╭╯│ | |
|   ╰╮ ╭╯│ │ | |
|    ╰─╯ ╰─╯ | |
|            | |
|   W I B    | +
|            |╱
+––––––––––––+
size 22
    ___ ___ ___ ___ ___ ___
    |;|_|;|_|;|_|;|_|;|_|;|
   ╱                     ╱|
  ╱                     ╱ |
_╱_ ___ ___ ___ ___ ___╱  |
|;|_|;|_|;|_|;|_|;|_|;|   |
|                     |   |
|   ╭─╮  ╭╮ ╭╮   ╭╮   |   |
|   ╰╮╰╮╭╯╰─╯╰╮ ╭╯╰╮  |   |
|    ╰╮╰╯   ╭─╯╭╯  │  |   |
|    ╭╯╭╮  ╭╯ ╭╯   │  |   |
|   ╭╯ ││ ╭╯  │    │  |   |
|   │  ╰╯ │   ╰╮  ╭╯  |   |
|   ╰╮    ╰╮   ╰╮╭╯   |   |
|    ╰╮    ╰─╮  ╰╯    |   |
|     ╰──────╯        |   |
|   _      _________  |   |
|  | | /| / /  _/ _ ) |   |
|  | |/ |/ // // _  | |   +
|  |__/|__/___/____/  |  ╱
|                     | ╱
+–––––––––––––––––––––+╱

card wobhouse #D8CFB8 9 solid
size 1
■
size 3
|;|;|
|WOB|
|___|
size 7
  _ _ _ _
_/_ _ _ _/|
|;|;|;|;|;|
|        ||
|        ||
|  WOB   |/
+––––––––+
size 12
    ___ ___ ___
    |;|_|;|_|;|
_╱_ ___ ___ __╱|
|;|_|;|_|;|_| ||
|            | |
|            | |
|            | |
|            | |
|            | |
|   W O B    | +
|            |╱
+––––––––––––+
size 22
    ___ ___ ___ ___ ___ ___
    |;|_|;|_|;|_|;|_|;|_|;|
   ╱                     ╱|
  ╱                     ╱ |
_╱_ ___ ___ ___ ___ ___╱  |
|;|_|;|_|;|_|;|_|;|_|;|   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|                     |   |
|  _      ______  ___ |   |
| | | /| / / __ \/ _ )|   |
| | |/ |/ / /_/ / _  ||   +
| |__/|__/\____/____/ |  ╱
|                     | ╱
+–––––––––––––––––––––+╱

card gate #A9A294 5 solid
size 1
∩
size 3
;_;
| |
| |
size 6
_ ___ _
;|_|;|_
|/   \|
|     |
|     |
|_   _|
size 10
_ _ ___ ___ _
|;|_|;|_|;|_|
|   .---.   |
|  /     \  |
| |       | |
| |       | |
| |       | |
| |       | |
)~~~"
    R"~~~(| |       | |
|_|       |_|

card fence #B98A54 1.4
size 1
#
size 2
+-+-+
| | |
size 3
_|__|__|_
_|__|__|_
 |  |  |

card wibbler #9BE3B0 2.6 solid
size 1
▪
size 2
╭╮╮
│◕│
size 4
╭╮╭╮
│◕◕│
│ ◡│
╰╯╰╯
size 7
 ╭╮╭╮╭╮
╭╯╰╯╰╯╰╮
│ ◕ ◕  │
│  ◡   │
│      │
│╭╮╭╮╭╮│
╰╯╰╯╰╯╰╯

card wobbler #BFA6F0 2.4 solid
size 1
▴
size 2
╭╮
◕◕
size 4
   ╭─╮
  ╭╯ ╰╮
 ╭╯ ◕◕╰╮
╭╯ ~~~~╰╮

card castle #D8CFB8 11 solid
size 1
■
size 3
+–+
|▦|
+–+
size 6
 +––––+
 ╱   ╱|
+––––+|
|101 ||
|010 |╱
+––––+
size 11
   +–––––––––+
  ╱         ╱|
 ╱         ╱ |
+–––––––––+  |
| ┌─┬─┬─┐ |  |
| │1│0│1│ |  |
| ├─┼─┼─┤ |  |
| │0│1│0│ |  +
| └─┴─┴─┘ | ╱
|  –   –  |╱
+–––––––––+
size 22
    +–––––––––––––––––––––––––––––––––––––––––
   ╱                                         ╱|
  ╱                                         ╱ |
 ╱                                         ╱  |
+–––––––––––––––––––––––––––––––––––––––––+   |
|  ┌─┬─┬─┬─┬─┬─┬─┬─┐                      |   |
|  │1│0│1│0│1│0│1│0│                      |   |
|  ├─┼─┼─┼─┼─┼─┼─┼─┤                      |   |
|  │0│1│0│1│0│1│0│1│                      |   |
|  ├─┼─┼─┼─┼─┼─┼─┼─┤                      |   |
|  │1│0│1│0│1│0│1│0│                      |   |
|  ├─┼─┼─┼─┼─┼─┼─┼─┤                      |   |
|  │0│1│0│1│0│1│0│1│                      |   |
|  ├─┼─┼─┼─┼─┼─┼─┼─┤                      |   |
|  │1│0│1│0│1│0│1│0│                      |   |
|  └─┴─┴─┴─┴─┴─┴─┴─┘                      |   |
|                                         |   |
|     ––––       ––––––       ––––––      |   |
|                                         |  ╱
|                                         | ╱
|                                         |╱
+–––––––––––––––––––––––––––––––––––––––––+

card shed #E9E2D0 7.5 solid
size 1
⌂
size 3
 ▁▁▁
│╲│╱│
│_│_│
size 6
  _____
 /     \
/_______\
| ┌─┬─┐ |
| │╲│╱│ |
|_│_│_│_|
size 10
    _________
  _/         \_
 /             \
/_______________\
 | ┌────┬────┐ |
 | │╲   │   ╱│ |
 | │ ╲  │  ╱ │ |
 | │  ╲o│o╱  │ |
 | │   ╲│╱   │ |
_|_│____│____│_|_
size 15
        _____________
    ___/             \___
  _/                     \_
 /                         \
/___________________________\
  | ┌─────────┬─────────┐ |
  | │╲        │        ╱│ |
  | │ ╲       │       ╱ │ |
  | │  ╲      │      ╱  │ |
  | │   ╲     │     ╱   │ |
  | │    ╲   o│o   ╱    │ |
  | │     ╲   │   ╱     │ |
  | │      ╲  │  ╱      │ |
  | │       ╲ │ ╱       │ |
__|_│_________│_________│_|__

card shedopen #E9E2D0 7.5 solid
size 1
⌂
size 3
 ▁▁▁
│███│
│███│
size 6
  _____
 /     \
/_______\
|┐█████┌|
|│█████│|
|┘█████└|
size 10
    _________
  _/         \_
 /             \
/_______________\
╲| ┌─────────┐ |╱
│╲ │█████████│ ╱│
│╱ │█████████│ ╲│
│╲ │█████████│ ╱│
│╱ │█████████│ ╲│
╲|_│█████████│_|╱
size 15
        _____________
    ___/             \___
  _/                     \_
 /                         \
/___________________________\
┌╲| ┌───────────────────┐ |╱┐
│╲  │███████████████████│  ╱│
│╱  │███████████████████│  ╲│
│╲  │███████████████████│  ╱│
│╱  │███████████████████│  ╲│
│╲  │███████████████████│  ╱│
│╱  │███████████████████│  ╲│
│╲  │███████████████████│  ╱│
│╱  │███████████████████│  ╲│
╲_|_│███████████████████│_|_╱

card shedlit #E9E2D0 7.5 solid glow
size 1
⌂
size 3
 ▁▁▁
│ooo│
│ooo│
size 6
  _____
 /     \
/_______\
|┐ooooo┌|
|│ooooo│|
|┘ooooo└|
size 10
    _________
  _/         \_
 /             \
/_______________\
╲| ┌─────────┐ |╱
│╲ │ooooooooo│ ╱│
│╱ │ooooooooo│ ╲│
│╲ │ooooooooo│ ╱│
│╱ │ooooooooo│ ╲│
╲|_│ooooooooo│_|╱
size 15
        _____________
    ___/             \___
  _/                     \_
 /                         \
/___________________________\
┌╲| ┌───────────────────┐ |╱┐
│╲  │ooooooooooooooooooo│  ╱│
│╱  │ooooooooooooooooooo│  ╲│
│╲  │ooooooooooooooooooo│  ╱│
│╱  │ooooooooooooooooooo│  ╲│
│╲  │ooooooooooooooooooo│  ╱│
│╱  │ooooooooooooooooooo│  ╲│
│╲  │ooooooooooooooooooo│  ╱│
│╱  │ooooooooooooooooooo│  ╲│
╲_|_│ooooooooooooooooooo│_|_╱

# the only tree for 400 km, what drove into it, who drove, and what stands there now
card acacia #A2BC5C 6 solid foot=#6B4A2B:.38
size 1
♣
size 2
.:.
 Y
size 4
 .'.....
:'◕  ◕'.:
   \ /
    |
size 7
     .,..,:.:.
  .:'  , .::, .:.
.,.' :◕  ,  ◕,  ':.
   ',:   % ''':'
      '\ ;/'
        \|
         |
size 11
         .'..:,.,.
    .:.'.  . .  ,:'''.
 .:' ' :,: ,' , :: .' ..
..   ,,  ◕  ':   ◕ ,: ,''.
''...   .    %  :,. '...'
    '`\.  .  ,  /,.'
        \ ':' //
         \   //
           \//
            ||
            ||
size 17
              ..:'.:.:.
        ..:':':   ,   ...,..
    ...':         ': :' :   ,,:.
 .':     '    ' '    ,   ':  :: ':.
.   '   :'      : .:       .  , . ':.
: . .  ',   ◕  .  ' :,  ◕  ' ',,: ..:
'::  , ',    '  ' ::'     ' ,:'  ,:'
   '`:'   .: : ' %    '  ,,,'''''
      '\\.:',  ' '  . .///''
         \\  '   '  ///
           \\     ///
             \\  ///
               \\//
                \|/
                 |||
                 |||
                /|||\
size 25
                       :,...''.:''''::
                 ;.'.:.  ': ,::,  ' ' ',',::
            :'..''.:   ':   :'. '.,  ,:   ' .:,::
       :,',..,    ..'' :  . : :  ...:  ,.'''   : .:..'
    ..''  ,,  : ,':',  '. ..,,  ':,.' ' ,   ',  ., ,.::.'
  :.:.   :  ,.         . , :. . '            ,'     ,   ..;
;' . . ' ''  ''         '  '. .. ,  .         ,: .,  :     ';
:.  .     .   .    ◕    '.::: :,. :,     ◕    ..   ,     ,,'.
 .' :':'    ' '         :   .' ' .:.          ,  :    , ,.:.
   '',..    . '        .  :  '.: ' : :        ,    :..',''
       ;::.' :'   .' ..   '   %  ' .:   , '  :   '.::.
            :: .   :     ,' '     ' .. . ,:,:.,';
              \\\\                         ////
                \\\\                     ////
                  \\\\                 ////
                    \\\\             ////
                      \\\\         ////
                        \\\\     ////
                           \\\|///
                            |||||
                            |||||
                            |||||
                            |||||
                            |||||
                           /|||||\

card lorry #8FA3A0 3.6 solid
size 1
▪
size 2
┌─┐
o═o
size 3
┌───┐
│   │
O═══O
size 5
 ┌────┐
┌┴────┴┐
│      │
│O╫╫╫╫O│
▐█════█▌
size 8
 ┌─────────┐
┌┴─────────┴┐
│┌────┬────┐│
││    │    ││
│└────┴────┘│
│(O)╫╫╫╫╫(O)│
╞═══════════╡
▐█▌       ▐█▌
size 13
   ╭─────────────╮
  ╭┴╳──╳──╳──╳──╳┴╮
 ╭┴───────────────┴╮
 │┌───────┬───────┐│
[││       │       ││]
 ││       │       ││
 │└───────┴───────┘│
 │ ╭─╮ ┌───────┐ ╭─╮│
 │ │O│ │╫╫╫╫╫╫╫│ │O││
 │ ╰─╯ └───────┘ ╰─╯│
╞═══════════════════╡
▐███▌           ▐███▌
▐███▌           ▐███▌
size 21
      ╭───────────────────╮
    ╭─┴──╳────╳────╳────╳─┴─╮
    │ ╲ ╱ ╲  ╱ ╲  ╱ ╲  ╱ ╲ ╱│
  ╭─┴───────────────────────┴─╮
  │ ┌───────────┬───────────┐ │
  │ │           │           │ │
┌┐│ │           │           │ │┌┐
││╪ │           │           │ ╪││
└┘│ │           │           │ │└┘
  │ │           │           │ │
  │ └───────────┴───────────┘ │
  ├───────────────────────────┤
  │ ╭───╮ ┌───────────┐ ╭───╮ │
  │ │ O │ │╫╫╫╫╫╫╫╫╫╫╫│ │ O │ │
  │ ╰───╯ │╫╫╫╫╫╫╫╫╫╫╫│ ╰───╯ │
  │       └───────────┘       │
╞═══════════════════════════════╡
╞═══════════════════════════════╡
 ▐█████▌                 ▐█████▌
 ▐█████▌                 ▐█████▌
 ▐█████▌                 ▐█████▌
size 27
          ╭─────────────────────────╮
       ╭──┴──╳─────╳─────╳─────╳────┴──╮
       │  ╲ ╱ ╲   ╱ ╲   ╱ ╲   ╱ ╲   ╱  │
       │   ╳   ╲ ╱   ╲ ╱   ╲ ╱   ╲ ╱   │
    ╭──┴───────────────────────────────┴──╮
    │  ┌───────────────┬───────────────┐  │
    │  │               │               │  │
    │  │               │               │  │
┌──┐│  │               │               │  │┌──┐
│  ╞╡  │               │               │  ╞╡  │
│  ││  │               │               │  ││  │
└──┘│  │               │               │  │└──┘
    │  │               │               │  │
    │  │               │               │  │
    │  └───────────────┴───────────────┘  │
    ├───)~~~"
    R"~~~(──────────────────────────────────┤
    │  ╭─────╮  ┌─────────────┐  ╭─────╮  │
    │  │ ╭─╮ │  │╫╫╫╫╫╫╫╫╫╫╫╫╫│  │ ╭─╮ │  │
    │  │ ╰─╯ │  │╫╫╫╫╫╫╫╫╫╫╫╫╫│  │ ╰─╯ │  │
    │  ╰─────╯  │╫╫╫╫╫╫╫╫╫╫╫╫╫│  ╰─────╯  │
    │           └─────────────┘           │
  ╞═════════════════════════════════════════╡
  ╞═════════════════════════════════════════╡
   ▐███████▌                       ▐███████▌
   ▐███████▌                       ▐███████▌
   ▐███████▌                       ▐███████▌
   ▐███████▌                       ▐███████▌

card driver #FFDD00 1 solid
size 1
▪
size 1
▙▟
size 2
█▄█
│-│
size 3
┌┐ ┌┐
◕└─┘◕
│ - │
size 4
┌─┐  ┌─┐
│◕└──┘◕│
│  --  │
└──────┘
size 5
┌──┐   ┌──┐
│◕ └───┘ ◕│
│         │
│   ───   │
└─────────┘
size 6
╭───╮     ╭───╮
│ ◕ │     │ ◕ │
│   ╰─────╯   │
│             │
│     ───     │
╰─────────────╯

card pipetree #34343E 6
size 1
Y
size 2
\|/
 |
size 4
\ | /
 \|/
  |
  |
size 7
o   |   o
 \  |  /
o-\ | /-o
   \|/
    |
    |
   _|_
size 11
 o     o     o
  \    |    /
o  \   |   /  o
 \  \  |  /  /
  \--\ | /--/
      \|/
       |
       |
       |
       |
     __|__
size 17
   o      o      o
    \     |     /
 o   \    |    /   o
  \   \   |   /   /
   \   \  |  /   /
 o--\---\ | /---/--o
     \   \|/   /
      `---|---'
          |
          |
          |
          |
          |
          |
          |
          |
       ___|___

card camel #7A5532 2.4 solid
size 1
.
size 1
.n,
size 2
 _/\_ ,
| || '
size 4
   _/\_  ,^
 ,/    \/ '
/ |`--'|
  |    |

# it always shows us the same side, so it goes away without turning its back
card moon #F2EBC8 30 solid full
size 1
•
size 3
 .---.
( ◕ ◕ )
 `-%-'
size 5
   .---.
 /       \
(  ◕   ◕  )
 \   %   /
   `---'
size 8
    .‾‾‾.‾‾‾.
  ( .      .  )
 (             )
/    ◕     ◕ .  \
\ .     %     . /
 \             /
  \  .      . /
    '___.___'
size 12
        .‾‾‾‾‾‾‾.
    (       .       )
  (    .       (_)    )
 (                     )
/                   .   \
(       ◕       ◕       )
(  .                    )
\           %        .  /
 \                     /
  \   (_)        .    /
    \        .      /
        '_______'
size 18
            .‾‾‾‾‾‾‾‾‾‾‾.
        (         o         )
      (                       )
    (                  (_)      )
  (      (_)                      )
 /                                 \
 (                                 )
/           ◕           ◕   (_)     \
(                                   )
(   (_)           %                 )
\                                   /
 (                              o  )
 \        .-.                      /
  \      (   )           (_)      /
    \     `-'                   /
      \                       /
        \          o        /
            '___________'
size 26
                   .‾‾‾‾‾‾‾‾‾‾‾‾‾.
              (                       )
           (            (_)              )
        (                        .-.        )
      (       .-.               (   )         )
     (       (   )               `-'           )
    (         `-'                               )
  /                                               \
  (                                               )
 (                                                 )
/                                        (_)        \
(                ◕                 ◕                )
(                                                   )
(                                                   )
(     (_)                 %                         )
\                                                   /
 \                                           (_)   /
  (                                               )
  \                                 .-.           /
    \          .-.                 (   )        /
     \        (   )                 `-'        /
      \        `-'                            /
        \                                   /
           \              (_)            /
              \                       /
                   '_____________'
size 36
                            .‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾.
                      (                           )
                  (                                   )
               (                  (_)                    )
            (                                .---.          )
          (                                 /     \           )
        (                                   |  .  |             )
       (            .-.                     \     /              )
     (             (   )                     `---'                 )
    (               `-'                                             )
   (                                                                 )
  /                                                                   \
  (                                                                   )
 /                                                        .-.          \
 (                                                       (   )         )
/                       ◕                       ◕         `-'           \
(                                                                       )
(                                                                       )
(        .-.                                                            )
(       (   )                                                           )
\        `-'                        %                                   /
 (                                                                     )
 \                                                            (_)      /
  (                                                                   )
  \                                                                   /
   \                .---.                                            /
    \              /     \                        .-.               /
     \             |  .  |                       (   )             /
       \           \     /                        `-'            /
        \           `---'                                       /
          \                                                   /
            \                        .-.                    /
               \                    (   )                /
                  \                  `-'              /
                      \                           /
                            '_______________'

card clipping #FFD9C9 .4
size 1
‿
)~~~";
const std::vector<std::pair<std::string, std::string>>& worlds() {
    static const std::vector<std::pair<std::string, std::string>> all = {
    {"away",
    R"~~~(# don't look: they are making something for you, and it gets no further while you watch. A thing to play: arrows turn your head (docs/land.md, Somebody is here).
mode vga
sky west=168 clouds=.10
hour 18.7
hour 19.9 at=34
hour 21.0 at=57
sea 7 colour=#2C5C8C
stuff turf f #5C9C48 #6A5A3C .,_:__'___ :___ grain=.3
grow island 0 6 25 y=10 high=1 rough=.5 stuff=turf
stuff far r #4C7A48 #456C44 .___,___ .___ grain=0
grow hill 4 29 13 high=6 rough=0 stuff=far under=far
put tree -9 17
put tree 11 19
put wibhouse -14 10
birds 0 22 -40 many=5 wide=12
spot

being wib -3 10
being wob 3 10
being scramble 1.5 -6
say wib "oh! hello." at=1 over=1.2
say wob "It is not ready." at=3 over=1.4
say wib "could you look the other way?" at=5.2 over=2
say wob "At the sea. Turn right round." at=8 over=2
shy wob at=10 over=45

# somebody has to keep an eye on you
walk scramble .5 -4.4 at=13 over=3
walk scramble -1.8 -6 at=22.6 over=2.6
look scramble -8,16,-40 at=25.4
look scramble us at=27.3
walk scramble .8 -4.2 at=30 over=2.8
say scramble "don't." at=27.5 over=.7
walk scramble 2.6 -8 at=36.6 over=3
look scramble 0,12,-60 at=39.8
look scramble us at=46
walk scramble .5 -4.6 at=46.3 over=2.6
say scramble "nearly." at=52 over=.8

say wib "are they looking?" at=12 over=1.4
say wob "No." at=14 over=.8
note C-2 at=16 tone=drop
note C-2 at=16.5 tone=drop
note C-2 at=17 tone=drop
put longbench 0 11 at=17
say wob "Left a bit." at=17.8 over=1.2
say wib "my left?" at=19.4 over=1
say wob "I have been wondering that for years." at=21 over=2.2
note G-1 at=24 tone=bass over=.6
note A-1 at=24.08 tone=croak over=.4
put lamp -5 13 at=24
say wib "ow." at=24.8 over=.7
say wob "That was the lamp." at=26 over=1.4
say wib "do you think they'll like it?" at=28.4 over=1.9
say wob "They stayed. That is a good sign." at=30.8 over=2.4
sing wib "la la, la" at=34 over=2.2
note E-4 at=34 tone=hum over=.7
note G-4 at=34.8 tone=hum over=.7
note C-4 at=35.6 tone=hum over=1
put lamp 5 13 at=33
say wob "Is it straight?" at=37 over=1.2
say wib "no." at=38.7 over=.7
say wob "Good." at=39.9 over=.8
walk wib -2.6 10.8 at=41 over=2
walk wob 2.6 10.8 at=41.5 over=2
sit wib at=43.6
sit wob at=44
say wib "leave a gap." at=45 over=1.2
say wob "I have left a gap. I measured somebody." at=47 over=2.4
say wib "ready?" at=50.4 over=.9
say wib "you can look now!" at=53 over=1.8
shy wib at=10 over=45
meet wib at=55.5
sing wib "it's a bench!" at=57 over=1.4
say wob "It is mostly a gap. The gap is yours." at=59.2 over=2.4
sing wib "come and sit down" at=62.6 over=2.6
look wib 0,10,-60 at=67
look wob 0,10,-60 at=67.4
look scramble 0,10,-60 at=66
walk scramble 0 7 at=66 over=5
stand scramble 0 11.2 at=71 y=12.2
sing wib "she likes you." at=72.6 over=1.6
say wob "Now you can't get up. That is the rule." at=75.6 over=2.6
note C-4 at=59 tone=bell over=1.5 loud=.3
note E-4 at=60 tone=bell over=1.5 loud=.3
note G-4 at=61 tone=bell over=1.5 loud=.3
note C-3 at=66 tone=drone over=6 loud=.4
note G-4 at=66 tone=bell over=2 loud=.3
note E-4 at=67.5 tone=bell over=2 loud=.3
note C-4 at=69 tone=bell over=2 loud=.3
note F-2 at=72 tone=drone over=5 loud=.4
note A-4 at=72 tone=bell over=2 loud=.3
note G-4 at=73.5 tone=bell over=2 loud=.3
note E-4 at=75 tone=bell over=2 loud=.3
note C-3 at=78 tone=drone over=7 loud=.4
note C-5 at=78.5 tone=bell over=3 loud=.3
note G-4 at=80 tone=bell over=3 loud=.25
note C-4 at=82 tone=bell over=4 loud=.25

# what they work to. It stops when you look.
tune "C-2:2 G-2:2 C-2:2 G-2:2 A-1:2 E-2:2 A-1:2 E-2:2 F-1:2 C-2:2 F-1:2 C-2:2 G-1:2 D-2:2 G-1:2 B-1:2" at=10.6 beat=.3 times=4 tone=bass loud=.28
tune "- E-3 G-3 E-3 - E-3 G-3 C-4 - C-3 E-3 C-3 - C-3 E-3 A-3 - A-2 C-3 A-2 - A-2 C-3 F-3 - B-2 D-3 B-2 - B-2 D-3 G-3" at=10.6 beat=.3 times=4 tone=pluck loud=.2
tune "E-4:3 D-4 C-4:2 G-3:2 A-3:3 B-3 C-4:4 A-3:3 C-4 F-4:2 E-4:2 D-4:8" at=20.2 beat=.3 times=3 tone=chip loud=.07
# and what is played on a bench
tune "C-2:8 A-1:8 F-1:8 G-1:8 C-2:8" at=66 beat=.6 tone=bass loud=.3
tune "- G-2 E-3 C-3 - G-2 E-3 C-3 - E-2 C-3 A-2 - E-2 C-3 A-2 - C-2 A-2 F-2 - C-2 A-2 F-2 - D-2 B-2 G-2 - D-2 B-2 G-2 C-3:6" at=66 beat=.6 tone=pluck loud=.2
length 90

answer wib "hey!"
answer wob "The sea is the other way."
answer wib "it isn't ready!"
answer wob "Nothing happens while you look." over=2
answer wib "you're very bad at this."
answer wob "I would look too."

camera .5 13.6 -.5 look=.5,12.4,10 lens=66 drift=.02
camera .5 13.6 -.5 look=.5,12.4,10 lens=66 at=64
camera .5 13.8 15.6 look=.5,15.3,-20 lens=80 drift=0 at=67 take=1
)~~~"},
    {"bow",
    R"~~~(# A rainbow, two of them looking at it, and whoever watches. Each has a rainbow of their own (docs/land.md).
# To see Wib's, take the camera lines out and write: camera from=wib look=0,330,990 lens=84
mode vga
sky west=159 clouds=0 tint=#9098B8
hour 18
grow flat 0 0 124 124 y=9 rough=0
grow hill -50 60 34 high=9 rough=0
grow hill 40 64 40 high=11 rough=0
put tree -26 12
put wibhouse -6 12
put pine 26 36
weather rain many=.55
rainbow at=0 over=3

being wib -11 -10
being wob 9 -10
look wib 0,20,60
look wob 0,20,60
sing wib "oh, look at it" at=4 over=3
say wob "Which one?" at=8.5 over=1.4
walk wib 6 -10 at=11 over=8
look wib us at=21
look wob us at=21.6
sing wib "oh, hello" at=23 over=2.5
say wob "What is yours by?" at=27 over=1.8

camera 0 15.5 -25 look=0,16,20 lens=88 drift=.05
camera 0 15.5 -25 look=0,16,20 at=20
camera 7.5 12.8 -18 look=7.5,12.6,0 at=27
length 32
)~~~"},
    {"edge",
    R"~~~(# The ground breaks up as they walk north, until a raft is all that is left. Snow, falling pieces, a bridge that builds itself.
sky west=0 clouds=.12
hour 16.8 at=0
hour 20.1 at=26
hour 21.8 at=36
fog 130
weather snow at=16 many=.8

grow flat 0 -6 44 70 y=14 thick=5 rough=1
grow path 0 -38 0 26 wide=2 stuff=sand
grow wood 0 -24 20 many=16 piece=autumn,pine,rock clear=4
grow edge -6 26
block grass 0 13 20
put lamp 3 -20
put arch 12 -13
put house -9 -20 turn=3
put stack 4 -3 at=8 fall=20
grow bridge 0 14 -4 0 14 22 at=7.5 over=8
raft bun basket 0 13 25 bob=.3
eyes 2 13 -12
sign "no more ground" -4 -2
take -9 -20 9 at=22 over=6

being wib 0 -34
being wob 0 -37
walk wib 0 -8 at=0 over=10
walk wob 0 -11 at=0 over=10.4
walk wib 0 21 at=12 over=8
walk wob 0 18 at=12.6 over=8
ride wib bun -1 0 at=22
ride wob bun 1 0 at=23
move bun 0 24 70 at=25 over=11
lamp on=wob colour=#FFC060 reach=10

sing wib "walk to the end with me?" at=3 over=3
say wob "the end of what?" at=6.4 over=1.8
sing wib "you'll know. it stops." at=16.5 over=3
say wob "i brought a lamp. in case it is also dark." at=26 over=3.4
sing wib "it's lovely and dark" at=30 over=3

camera 26 40 -70 look=0,14,-20
camera follow=wib away=15 up=5 around=-30 at=7
camera follow=wib away=13 up=6 around=20 at=17
camera follow=wib away=14 up=1 around=-16 at=26
camera follow=bun away=36 up=3 around=-8 at=36
length 36
)~~~"},
    {"hill",
    R"~~~(# Up the hill to the tower, on five displays: amber, CGA, EGA, sixteen of EGA's 64, and VGA.
sky west=4 clouds=.24
hour 10 at=0
hour 14 at=18
hour 19.7 at=33
hour 21.2 at=44
sea 3
mode amber
mode cga at=4
mode ega at=8
mode ega64 at=12
mode vga at=16

grow island 0 0 36 y=5 high=2
grow hill 0 6 23 high=11 rough=.2
grow path 0 -32 0 2 wide=2
put tower 5 6
put wibhouse -21 -2
put castle 23 12
put gate 0 -20
put lamp 3 -14
put lamp -9 7
grow wood 0 0 31 many=20 piece=tree,tree,pine,blossom clear=20
grow wood 0 0 30 many=22 piece=flower,bush,sapling clear=14 apart=2
birds 0 24 10 many=7

being wib -1 -31
being wob 1 -33
being scramble -6 4
walk wib -1 -18 at=1 over=9
walk wob 1 -20 at=1 over=9
walk wib -3 4 over=15
walk wob 1 4 over=15.6
sit wib at=30
sit wob at=31

say wib "is it far?" at=5.5 over=2
say wob "it is up." at=9.5 over=2
say wib "what is up there?" at=17 over=2.4
say wob "less hill." at=20 over=2
say wib "it's going." at=34 over=2
say wob "it does that. it is on a loop." at=37 over=3.4

camera 0 27 -78 look=0,9,0
camera follow=wob away=16 up=4 around=-8 at=11
camera follow=wob away=15 up=3 around=8 at=20
camera 0 18.5 -8.5 look=0,18.6,6 at=29
camera 0 19 -10 look=0,19.6,6 at=44
length 44
)~~~"},
    {"said",
    R"~~~(# There is no way across. Wob says what they would need, and it holds; it holds for as long as somebody remembers it.
size 96 56 96
sky west=10 clouds=.2
hour 17.5 at=0
hour 20.6 at=38
mode ega
mode vga at=21

grow island 0 -24 17 y=20 high=2 rough=.6
grow island 0 24 17 y=20 high=2 rough=.6
grow path 0 -32 0 -12 wide=3
grow path 0 13 0 26 wide=3
put gate 0 -29
put wibhouse 5 28
put lamp -4 -14
put lamp 4 15
put tree -9 -17
put pine -12 -22
put tree 10 -19
put pine 13 -25
put bush -7 -14
put flower 7 -13
put flower -6 -20
put blossom -9 17
put blossom 9 17
put blossom -12 24
put tree -6 29
put pine 12 27
put flower 6 13
put bush -6 14
birds 0 28 10 many=5

being wib -2.6 -27
being wob 2.6 -28
being scramble 3 19
walk wib -3 -13 at=.5 over=6
walk wob 3 -13 at=.5 over=6.4
say wib "that's all the ground." at=7.4 over=2
say wob "it would have to hold us both all the way to the other side" at=10.5 over=5.4
road "it would have to hold us both all the way to the other side" 0 -11 0 13 wide=9 by=wob at=10.6 over=5.2 lasts=16
say wib "say it again." at=17.4 over=1.8
walk wib -3 14 at=19.5 over=9
walk wob 3 14 at=19.7 over=9
say wob "no. once is what there is." at=20.6 over=2.8
say wib "it's going." at=30.4 over=1.8
say wob "we're over." at=33 over=2

camera -14 32 -52 look=0,20,-8
camera 0 29 -26 look=0,18.5,3 at=9
camera 0 31 -24 look=0,18,4 at=17
camera follow=wob away=15 up=7 at=24
camera 14 29 -4 look=0,20,12 at=31
camera 15 30 -6 look=0,20,11 at=38
length 38
)~~~"},
    {"small",
    R"~~~(# A small world. tools/land.py words lists everything a line can say.
sky west=300 clouds=.2
hour 15 at=0
hour 19.7 at=30
hour 21.4 at=44
sea 8

grow island 0 0 26 y=10 high=3
grow hill 4 9 15 high=12
grow path -14 -14 -4 -5 wide=2 bend=2
grow steps -4 -5 3 9 wide=2 bend=-4
grow wood 2 -2 23 many=14 piece=tree,pine,blossom clear=12
put house -12 -4 turn=1
put lamp -5 -10
put lamp 0 -2
put lamp 7 5
birds 4 34 4 many=5

being wib -13 -13
being wob -15 -14
being scramble 6 9
walk wib -4 -6 at=1 over=8
walk wob -6 -6 at=1.4 over=8.2
walk wib 0 2 over=6
walk wob -2 0 over=6
walk wib 3 9 over=5
walk wob 1 8 over=5.4
walk wib 2 11 over=1.5
walk wob 0 7 over=1.5
sit wib at=25
sit wob at=26

sing wib "is it far?" at=5 over=2.6
say wob "it is 31 steps. i counted yesterday." at=8.2 over=3
sing wib "then why are we going slowly?" at=19 over=3.6
say wob "because it is only 31." at=28.5 over=3
sing wib "...count them again tomorrow?" at=33 over=3.6

camera 50 44 -80 look=0,14,0
camera follow=wib away=26 up=10 around=20 at=9
camera follow=wib away=14 up=6 around=20 at=18
camera follow=wib away=11 up=4 around=-50 at=26
camera follow=wib away=14 up=3 around=-65 at=34
camera follow=wib away=30 up=9 around=-60 at=44
length 44
)~~~"},
    {"thread",
    R"~~~(# A garden at night in lines on black. One sentence goes through it as a thread.
drawn lines
sky west=0 clouds=0
hour 22
sea 3
grow island 0 0 30 y=5 high=1 rough=.3
grow hill 4 10 18 high=10 rough=0
grow path 0 -28 0 2 wide=2
put house -12 -6
put tower 6 11
put castle 18 6
put lamp 3 -14
put lamp -5 0
grow wood 0 0 27 many=16 piece=tree,pine,flower clear=9
birds 0 24 10 many=5
being wib -2 -24
being wob 1 -25
being scramble -3 -10
walk wib -2 4 at=2 over=16
walk wob 2 3 at=2.6 over=16
thread "the light came in this morning and went along the table and stopped at the cup and we thought, who put the cup there, and nobody had" -10 12 -6 -14 17 -10 -8 12 -16 0 8 -18 6 11 -12 2 14 -4 8 18 4 6 26 11 14 24 14 30 20 20 at=1 over=18 
say wib "is that ours?" at=4 over=2
say wob "it has our handwriting." at=7 over=2.4
camera -14 20 -52 look=0,9,0
camera follow=wib away=17 up=5 around=-20 at=11
camera 10 26 -30 look=4,14,8 at=20
length 21
)~~~"},
    };
    return all;
}
}
