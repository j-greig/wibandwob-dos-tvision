// Written by app/land/embed.py. Do not edit.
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
# extras: solid (filled to its outline, no legs)   ega=#RRGGBB (its colour when there are only 16)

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

card tower #D8CFB8 6 solid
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
)~~~";
}
