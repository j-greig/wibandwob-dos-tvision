R"~~~(
# Pieces drawn a layer at a time, from the ground up. One letter is one block; . is nothing.
# g grass  m moss  d dirt  s stone  o ore  w wood  l leaves  p pine  b brick  k plank  a glass  n sand  i snow  t path  c cloth  * lamp  T words
# "again 3" repeats the layer before. A piece stands with its middle on x, y, on whatever ground is there.

piece tree
.....
.....
..w..
.....
.....
again 2
layer
.lll.
lllll
llwll
lllll
.lll.
again 1
layer
.....
.lll.
.lll.
.lll.
.....
layer
.....
.....
..l..
.....
.....

piece sapling
.w.
layer
lll
lll
lll
layer
.l.

piece pine
.....
.....
..w..
.....
.....
again 1
layer
.ppp.
ppppp
ppwpp
ppppp
.ppp.
layer
.....
.ppp.
.pwp.
.ppp.
.....
layer
..p..
.ppp.
ppwpp
.ppp.
..p..
layer
.....
.ppp.
.ppp.
.ppp.
.....
layer
.....
..p..
.ppp.
..p..
.....
layer
.....
.....
..p..
.....
.....

piece gate
ss.....ss
ss.....ss
again 7
layer
sssssssss
sssssssss
layer
s.s.s.s.s
s.s.s.s.s

piece house
bbbbbbb
b.....b
b.....b
b.....b
bbb.bbb
layer
bbbbbbb
b.....b
b.....b
b.....b
bbb.bbb
layer
bbabbab
b.....b
b.....b
b.....b
bab.bab
layer
bbbbbbb
b.....b
b..*..b
b.....b
bbbbbbb
layer
kkkkkkk
kkkkkkk
kkkkkkk
kkkkkkk
kkkkkkk
layer
.......
kkkkkkk
kkkkkkk
kkkkkkk
.......
layer
.......
.......
kkkkkkk
.......
.......

piece tower
.sssss.
sssssss
sssssss
sssssss
sssssss
sssssss
.ss.ss.
again 2
layer
.sssss.
sssssss
sssssss
sssssss
sssssss
sssssss
.sssss.
again 2
layer
.ssass.
sssssss
sssssss
asssssa
sssssss
sssssss
.ssass.
layer
.sssss.
sssssss
sssssss
sssssss
sssssss
sssssss
.sssss.
again 3
layer
s.s.s.s
.......
s.....s
...w...
s.....s
.......
s.s.s.s
layer
...w...
again 1
layer
...wccc
again 1

piece lamp
w
again 2
layer
*

piece post
w
again 1

piece bench
w.w
layer
kkk

piece rock
.ss.
ssss
.ss.
layer
....
.ss.
....

piece stairs
kkk
kkk
kkk
kkk
layer
kkk
kkk
kkk
...
layer
kkk
kkk
...
...
layer
kkk
...
...
...

piece bridge
w...w
.....
.....
.....
.....
w...w
layer
kkkkk
kkkkk
kkkkk
kkkkk
kkkkk
kkkkk
layer
w...w
.....
w...w
.....
.....
w...w

piece stage
sssssssss
sssssssss
sssssssss
sssssssss
layer
kkkkkkkkk
kkkkkkkkk
kkkkkkkkk
kkkkkkkkk

piece kiosk
kkkkk
k...k
k...k
kkkkk
layer
kkkkk
k...k
k...k
.....
layer
kkkkk
k.*.k
k...k
k...k
layer
ccccc
ccccc
ccccc
ccccc
)~~~"
