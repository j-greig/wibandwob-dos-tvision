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
#   size N         the next N rows are the drawing. % is the mouth (in a solid drawing with more than one, they are leaves), ◕ blinks. For a being, the head ends at the row with ┬.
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
# What is lost at sea, and what it meets there. The four toys were made for a bath: they sit in water up to their last row.

card duck #FFE14A 1.5 solid
size 1
▸
size 2
(◕)>
\__/
size 3
  _
_(◕)>
\___/
size 5
     __
    /◕ \
|\__\  _>
( `--' )
 `----'
size 8
        .--.
       / ◕  \__
       \   (__/
|\      )   )
| \____/    )
(   `--.    )
 \    -'   /
  `-------'

card beaver #E8483C 1.5 solid
size 1
◂
size 2
(◕◕)
\""/
size 3
 n__n
(◕◕ )__
 \""/##
size 5
  _   _
 (_)_(_)
 (◕  ◕ )__
  \_""_/ ##
   `---'###
size 8
   _    _
  (_)--(_)
  /      \
 (  ◕  ◕  )
  \  ()  /____
  |`-""-'| ####
  |  ""  |#####
   `----'-####

card turtle #4FA3FF 1.5 solid
size 1
▾
size 2
 .-.
◕\_/
size 3
  .--.
◕/_/\_\
 `u--u'
size 5
     .---.
 __ /_/ \_\
(◕ )_\_/_/_\
 `-.______/>
   `u'  `u'
size 8
        _.---._
      .'\_/ \_/`.
 ___ /_/ \_/ \_\_\
/ ◕ \ \_/ \_/ \_/|
\__  )_\_/_\_/__/_
   `-.__________.>
     (_)    (_)
      `      `

card frog #5FD45A 1.5 solid
size 1
▴
size 2
◕__◕
\__/
size 3
 ◕_◕
(___)
/u_u\
size 5
  _    _
 (◕)__(◕)
 (  ``  )
/ \____/ \
\uu\__/uu/
size 8
   __     __
  /◕ \___/ ◕\
  \__/   \__/
 /  `-----'  \
(  .       .  )
 \  `-----'  /
/ |\_______/| \
\uuu)     (uuu/

card ship #C8D0D8 9 solid
size 1
▄
size 3
 _|_
_|_|__
\____/
size 6
 ___|_
|_::_|
|____|__________________
\                      /
 \  o o              _/
  `-----------------'
size 10
    _|_
  _|___|_
 | o o o |                               |
 |_______|                               |\
 | o o o |                               | \
_|_______|_______________________________|__\
\                                           /
 \   o  o  o                               /
  \                                      _/
   `------------------------------------'
size 14
      __|__
    _|_____|_
   | _  _  _ |
   ||_||_||_||                                             |
   |_________|                                             |\
   | _  _  _ |                                             | \
   ||_||_||_||                                             |  \
___|_________|_____________________________________________|___\
\                                                              /
 \    o   o   o                                               /
  \                                                          /
   \                                                        /
    \                                                    __/
     `--------------------------------------------------'

card palm #5FD45A 7 solid foot=#C8965A:.6
size 1
♣
size 3
\|/
 |
 |
size 6
_\\|//_
/ /|\ \
  /|\
   |
   /
  /
size 10
  __ \ / __
 /  `\|/'  \
/ .--/|\--. \
 /  / o \  \
/  /  \  \  \
      /
      \
      /
     /
     \
size 14
   ___  \  /  ___
 .'   `\ \/ /'   `.
/  .---.`||'.---.  \
 /'  .--/oo\--.  `\
/  /'   \o /   `\  \
  /     / \      \
        ) |
        | )
        ) |
       | /
       ) |
      | /
      ) |
     /  |

card lighthouse #F4F0E4 14 solid glow
size 1
I
size 3
_o_
| |
|_|
size 7
 _^_
 |o|
 `-'
 |#|
 | |
/ # \
|___|
size 12
   _^_
  /___\
  |o o|
 _|___|_
  |   |
  |###|
  |   |
 /#####\
 |     |
 |#####|
/   _   \
|__| |__|

card iceberg #CFEFFF 8 solid
size 1
^
size 3
  /\_
 /  \/\
/_____\
size 7
      /\
     /  \_   /\
    / .   \_/  \
   /   \    \   \_
  / /   \_   \    \
 / /   \  \      . \
/_/_____\__________\
size 12
            /\
           /  \
          / .  \_
         /   \   \      /\
        /     \   \    /  \_
       /  /    \_  \__/ .   \
      /  /   .   \     \     \_
     /  /         \_    \   .  \
    /     \    .    \    \      \
   /   /   \         \_        . \
  /   /     \_   .     \    \     \
 /___/________\_________\____\_____\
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
()~~~"
    R"~~~(♣)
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
| |       | |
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
si)~~~"
    R"~~~(ze 11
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
    ├─────────────────────────────────────┤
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
               (                  (_)                    ))~~~"
    R"~~~(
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
    {"book",
    R"~~~(# A book lies shut. Wob reads it, and what is read stands up.
size 96 48 64
sky west=300 clouds=.15
hour 15.5 at=0
hour 19.4 at=27
hour 21.6 at=36
mode ega
mode vga at=17
grow flat -20 0 40 44 y=14 thick=2 rough=0
grow flat 20 0 40 44 y=14 thick=2 rough=0
fold east 0 180
fold east 0 0 at=2.2 over=5
fold east 0 180 at=29.2 over=3.6
grow path -34 -6 34 -6 wide=3 bend=4
put wibhouse -20 9
put flower -12 -12
put blossom -30 -14
put flower 27 -14
put tree 11 5 pop=.6 at=9.9
put tree 21 8 pop=.6 at=11.8
put bush 30 2 pop=.6 at=14.7
being wib -8 -7 at=15.7 pop=.5
being wob -3 -7 at=16.4 pop=.5
being scramble 17 -9 at=8
walk wib 15 -7 at=18.6 over=6
walk wob 8 -7 at=18.9 over=6
say wob "page one." at=7.5 over=1
say wob "a tree." at=9.47 over=.8
say wob "another tree." at=11.05 over=1
say wob "a bush, for balance." at=13.03 over=1.9
sing wib "and us" at=15.79 over=2.76
sing wib "it stands up when we look" at=18.95 over=4.34
say wob "and when we don't?" at=24.08 over=1.24
sing wib "read it again" at=27.63 over=3.55
voice wobinside colour=#FFDD00
say wobinside "page one." at=34.34 over=1.2
camera -32 36 -54 look=-14,17,0
camera -4 32 -50 look=0,18,0 at=7
camera 4 29 -40 look=5,18,0 at=12
camera -2 27 -36 look=-1,18,0 at=16.5
camera 8 25 -32 look=7,18,0 at=22
camera -4 32 -50 look=0,20,0 at=28
camera -30 34 -54 look=-14,18,0 at=33
length 38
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
    {"planet",
    R"~~~(# Home is one step behind them. They go the other way, which is also the way home.
size 104 56 104
sky west=80 clouds=.12
hour 13
mode vga
grow flat 0 0 102 102 y=20 thick=8 rough=0
planet 16
grow hill 26 7 9 high=3
grow hill -26 -9 9 high=3
grow path -51 -1 51 -1 wide=3
put wibhouse -3.5 4
put tree -11 3
put pine -15 6
put flower 5 2
put flower -6 -9
put flower 3 -7
put bush 9 -10
put blossom 12 3
put pine 16 7
put tree 20 4
put flower 22 3
put tower 30 5
put blossom 36 7
put lamp 40 2
put pine 44 7
put pine 48 4
put lamp -44 2
put pine -40 7
put tree -36 5
put lamp -30 2
put blossom -24 3
put tree -20 6
put bush -14 -10
put tree 4 -16
put pine -9 -18
put flower 12 -15
put blossom -4 -27
put lamp 7 -28
put pine 18 -26
put pine -20 -27
being wib 1.5 -1.5
being wob -1.5 -1.5
being scramble 6 0
walk wib 50 -1.5 at=11.4 over=14.6
walk wob 50 -1.5 at=11.9 over=15.4
stand wib -50 -1.5 at=26
stand wob -50 -1.5 at=27.3
walk wib -2.5 -1.5 at=26 over=15
walk wob -5.5 -1.5 at=27.3 over=14.4
sing wib "let's go home" at=1.43 over=1.9
say wob "it is behind us. it is one step." at=3.81 over=2.8
sing wib "no. the long way" at=7.86 over=2.86
sing wib "the long way round, the long way round" at=14.29 over=6.19
sing wib "it's dark on this side, it's dark on this side" at=22.86 over=5.71
say wob "that is only the back." at=30.48 over=1.54
sing wib "I can see our house" at=34.76 over=3.33
say wob "one hundred steps." at=41.9 over=1.67
sing wib "again" at=44.76 over=1.9
camera 0 27 -20 look=0,22,0
camera 0 30 -26 look=0,20,0 at=5
camera 0 36 -58 look=0,11,0 at=9.5
camera follow=wib away=30 up=6 at=14
camera follow=wib away=22 up=5 at=21
camera follow=wib away=24 up=5 at=36
camera follow=wib away=22 up=4 at=43
camera 0 34 -62 look=0,10,0 at=49
length 50
)~~~"},
    {"said",
    R"~~~(# There is no bridge. Wob says one, and it holds as long as nobody doubts a word of it.
size 140 64 50
sky west=330 clouds=.2
hour 16 at=0
hour 19.2 at=30
hour 21 at=52
mode vga

grow flat -46 0 36 26 y=30 thick=14 rough=0
grow flat 46 0 36 26 y=30 thick=14 rough=0
grow path -64 -10 -28 -10 wide=3
grow path 28 -10 64 -10 wide=3
put wibhouse -47 5
put tree -36 2
put pine -57 5
put flower -32 -5
put bush -41 -3
put wobhouse 44 4
put lamp 31 -4
put pine 35 6
put flower 36 -4
birds 0 46 14 many=5 wide=10

being wib -44 -11.5
being wob -40 -11.5
being scramble 39 -9
walk wib -34 -11.5 at=.3 over=3.4
walk wob -30 -11.5 at=.3 over=3.2
say wob "there is no bridge." at=3.07 over=1.3
sing wib "then say one" at=6.14 over=3.07
say wob "it" at=9.55 over=.7
say wob "will" at=10.91 over=.7
say wob "hold" at=12.27 over=.7
say wob "us" at=13.64 over=.7
say wob "both" at=15 over=.8
span "it" -28 -11 -22 -11 y=30 tall=7 by=wob at=9.55
span "will" -22 -11 -8 -11 y=30 tall=7 by=wob at=10.91
span "hold" -8 -11 6 -11 y=30 tall=7 by=wob at=12.27
span "us" 6 -11 14 -11 y=30 tall=7 by=wob at=13.64
span "both" 14 -11 28 -11 y=30 tall=7 by=wob at=15 until=29.66
walk wob 11 -11.5 at=17.7 over=10.6
walk wib 7 -11.5 at=17.8 over=10.7
sing wib "it will hold us, it will hold us" at=19.09 over=5.8
sing wib "both?" at=28.64 over=1.02
say wob "both!" at=32.39 over=.8
span "both" 14 -11 28 -11 y=30 tall=7 by=wob at=32.39
walk wob 32 -11.5 at=33.8 over=8.6
walk wib 28.5 -11.5 at=33.9 over=8.7
sing wib "both of us, both of us" at=35.11 over=6.14
say wob "now nobody say anything." at=46.36 over=2.1

camera -37 36 -46 look=-35,29,-11 drift=.05
camera -25 35 -48 look=-23,28,-11 at=7
camera -21 34 -50 look=-20,27,-11 at=9.4
camera -14 34 -57 look=-14,27,-11 at=12.3
camera -4 35 -70 look=-4,27,-11 at=15.2
camera -18 34 -45 look=-18,28,-11 at=20.5
camera 10 33 -43 look=11,28,-11 at=28.4
camera 14 33 -43 look=14,28,-11 at=33
camera 26 34 -46 look=25,28,-11 at=41
camera 3.5 35 -70 look=3.5,27,-11 at=46
camera 3.5 36 -72 look=3.5,27,-11 at=52
length 52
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
    {"street",
    R"~~~(# The road goes up, so they go up, and home is overhead.
size 48 40 128
sky west=250 clouds=.1
hour 13 at=0
hour 20.6 at=36
mode vga
grow flat 0 20 30 84 y=12 thick=2 rough=0
grow path 0 -20 0 61 wide=5 stuff=stone
fold north 8 0
fold north 8 55 at=3 over=5
fold north 24 0
fold north 24 55 at=4.5 over=5
fold north 40 0
fold north 40 55 at=6 over=5
put wobhouse 10 -2
put lamp -5 -8
put tree -10 0
put tree 9 14
put pine -9 18
put lamp 4 22
put blossom -9 30
put pine 10 31
put lamp -4 38
put wibhouse -9 48
put tree 9 47
put flower 6 54
being wib -1.5 -12
being wob 1.5 -12
being scramble -4 54
walk wib -1.5 47 at=11.2 over=20
walk wob 1.5 45 at=11.6 over=20.4
say wob "the road has gone up." at=6.85 over=1.25
sing wib "then we go up" at=11.09 over=3.26
say wob "which way is down?" at=15.65 over=1.32
sing wib "wherever I put my feet" at=18.59 over=4.24
say wob "I can see our house. it is above us." at=23.48 over=2.94
say wob "or we are above it." at=28.7 over=1.31
sing wib "hello" at=31.63 over=2.93
camera 3 21 -42 look=0,14,8
camera -5 25 -46 look=0,24,10 at=11
camera -3 25 -38 look=0,28,12 at=20
camera 3 22 -24 look=0,36,14 at=29
camera 3 24 -22 look=0,40,14 at=36
length 36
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
    {"us",
    R"~~~(# us: one heap of blocks: it says WIB from the south, WOB from the east, US from straight above. A thing to play (docs/land.md, view).
mode vga
drawn lines
hour 13
sky noon=89
sky clouds=.12
stuff ink K #F4F0E0 #E0447C us wib flat grain=0 east=#E8B020 eastmarks=wob
stuff lawn f #3F6A58 #35584C .___,____ .___ grain=0
plain 8 stuff=lawn
fill ink 0 19 -8 15 1 1
fill ink 0 19 -7 15 1 1
fill ink -6 19 -6 2 1 1
fill ink -1 19 -6 2 1 1
fill ink 7 19 -6 2 1 1
fill ink -6 19 -5 2 1 1
fill ink -1 19 -5 2 1 1
fill ink 7 19 -5 2 1 1
fill ink -6 19 -4 2 1 1
fill ink -1 19 -4 2 1 1
fill ink 7 19 -4 2 1 1
fill ink -6 19 -3 2 1 1
fill ink -1 19 -3 2 1 1
fill ink 7 19 -3 2 1 1
fill ink -6 19 -2 2 1 1
fill ink -1 19 -2 2 1 1
fill ink 7 19 -2 2 1 1
fill ink -6 19 -1 2 1 1
fill ink -1 19 -1 2 1 1
fill ink 4 19 -1 7 1 1
fill ink -6 19 0 2 1 1
fill ink -1 19 0 2 1 1
fill ink 4 19 0 7 1 1
fill ink -6 19 1 2 1 1
fill ink -1 19 1 2 1 1
fill ink 2 19 1 2 1 1
fill ink -6 19 2 2 1 1
fill ink -1 19 2 2 1 1
fill ink 2 19 2 2 1 1
fill ink -6 19 3 2 1 1
fill ink -1 19 3 2 1 1
fill ink 2 19 3 2 1 1
fill ink -6 19 4 2 1 1
fill ink -1 19 4 2 1 1
fill ink 2 19 4 2 1 1
fill ink -6 19 5 2 1 1
fill ink -1 19 5 2 1 1
fill ink 2 19 5 2 1 1
fill ink -6 19 6 2 1 1
fill ink -1 19 6 2 1 1
fill ink 2 19 6 2 1 1
fill ink -6 19 7 2 1 1
fill ink -1 19 7 2 1 1
fill ink 4 19 7 7 1 1
fill ink -6 19 8 2 1 1
fill ink -1 19 8 2 1 1
fill ink 4 19 8 7 1 1
fill ink -4 20 -7 1 1 1
fill ink 0 20 -7 1 1 1
fill ink 5 20 -7 1 1 1
fill ink -6 20 -5 1 1 1
fill ink 6 20 -1 1 1 1
fill ink 4 20 0 2 1 1
fill ink -1 20 1 1 1 1
fill ink -6 20 4 1 1 1
fill ink 1 20 5 1 1 1
fill ink -6 20 6 1 1 1
fill ink 1 20 7 1 1 1
fill ink -5 21 -8 1 1 1
fill ink -3 21 -8 1 1 1
fill ink 0 21 -8 1 1 1
fill ink 3 21 -8 1 1 1
fill ink -7 21 -6 1 1 1
fill ink -7 21 -4 1 1 1
fill ink -7 21 -2 1 1 1
fill ink -7 21 2 1 1 1
fill ink -7 21 4 1 1 1
fill ink 7 21 8 1 1 1
fill ink -5 22 -8 1 1 1
fill ink -3 22 -8 1 1 1
fill ink 0 22 -8 1 1 1
fill ink 3 22 -8 1 1 1
fill ink -7 22 -6 1 1 1
fill ink -7 22 -4 1 1 1
fill ink -7 22 -2 1 1 1
fill ink -7 22 2 1 1 1
fill ink -7 22 4 1 1 1
fill ink 7 22 8 1 1 1
fill ink -5 23 -8 1 1 1
fill ink -3 23 -8 1 1 1
fill ink 0 23 -8 1 1 1
fill ink 6 23 -6 1 1 1
fill ink 6 23 -4 1 1 1
fill ink 6 23 -2 1 1 1
fill ink -7 23 2 1 1 1
fill ink -7 23 4 1 1 1
fill ink -7 23 5 1 1 1
fill ink -7 23 6 1 1 1
fill ink 4 23 7 3 1 1
fill ink -3 24 -8 1 1 1
fill ink 0 24 -8 1 1 1
fill ink 3 24 -8 1 1 1
fill ink -7 24 -4 1 1 1
fill ink 7 24 -2 1 1 1
fill ink -7 24 2 1 1 1
fill ink -7 24 4 1 1 1
fill ink 7 24 8 1 1 1
fill ink -3 25 -8 1 1 1
fill ink 0 25 -8 1 1 1
fill ink 7 25 -4 1 1 1
fill ink 7 25 -2 1 1 1
fill ink -7 25 2 1 1 1
fill ink -7 25 4 1 1 1
fill ink 3 25 8 1 1 1
fill ink -3 26 -8 1 1 1
fill ink 0 26 -8 1 1 1
fill ink -1 26 -4 1 1 1
fill ink 6 26 -1 1 1 1
fill ink -7 26 0 1 1 1
fill ink 4 26 0 2 1 1
fill ink -1 26 1 1 1 1
fill ink 1 26 4 1 1 1
fill ink -1 26 5 1 1 1
fill ink -1 26 6 1 1 1
fill ink 5 26 7 1 1 1
being wib -4 -1
being wob 5 -5
being scramble 0 6
camera 647 455 -624 look=0,17,0 lens=1.117 drift=0 at=0
camera 562 424 -720 look=0,17,0 lens=1.117 drift=0 at=50
say wib "it's saying something." at=1.5 over=1.6
say wob "It is rubble." at=4.5 over=1.4
say wib "go round it!" at=8 over=1.2
say wob "Or over it." at=20 over=1.3
say scramble "or stay here." at=32 over=1.4
view wib "wib! it's me!" around=0
view wib "still me." around=0
view wib "I like it here." around=0
view wob "No. Wob. It is me." around=-90
view wob "Still me." around=-90
view wob "I am on my side." around=-90
view scramble "biw." around=180
view scramble "bow." around=90
view wib "oh. it's us." up=88 over=2
view wob "The ground has said so the whole time." up=88 over=3
view scramble "there's a cat in it." up=88 over=2
length 50
)~~~"},
    };
    return all;
}
}
