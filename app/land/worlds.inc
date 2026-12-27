R"~~~(
world hill
# the two of them, up a hill, with everything snapped round it
ground w=96 d=96 h=6
sea h=4
hill x=50 y=52 r=22 h=13
hill x=22 y=68 r=13 h=6
hill x=78 y=72 r=12 h=8
dip x=74 y=26 r=13 h=5
path x=34 y=16 to=40,34;50,50
house x=30 y=26 turn=1
gate x=36 y=17
tree x=22 y=36
tree x=40 y=68
tree x=62 y=36
tree x=66 y=50
sapling x=28 y=44
pine x=18 y=66
pine x=24 y=70
pine x=80 y=70
pine x=74 y=76
bench x=54 y=54 turn=1
lamp x=44 y=36
rock x=64 y=24
trees x=16 y=52 r=10 n=6 of=sapling
clouds n=9 h=34

world edge
# the land stops. the path does not
ground w=112 d=56 h=14
cut x=84
hills n=7 h=4
path x=6 y=28 to=83,28 wide=3
strip x=84 y=28 to=104,28
gate x=70 y=28 turn=1
tree x=22 y=38
tree x=44 y=40
tree x=60 y=16
house x=34 y=42
lamp x=52 y=32
lamp x=78 y=32
rock x=66 y=36
trees x=30 y=12 r=11 n=8 of=pine
crumbs x=94 y=28 r=16 n=26
clouds n=8 h=36

world night
# somebody left a light on
ground w=96 d=96 h=6 of=snow
hills n=9 h=5
path x=48 y=8 to=46,30;50,46;48,70 wide=3
house x=48 y=76
trees x=24 y=40 r=22 n=34 of=pine
trees x=74 y=44 r=20 n=34 of=pine
lamp x=43 y=28
lamp x=54 y=50
lamp x=43 y=66
bench x=54 y=28

world words
# a hill you can read
ground w=88 d=80 h=5
sea h=4
speak x=44 y=44 r=19 h=15 text="when we get to the top we will be able to see where we were "
tree x=16 y=30
tree x=72 y=34
sapling x=20 y=22
path x=44 y=8 to=44,26
sign x=34 y=16 text="UP"
clouds n=6 h=33

world pieces
# one of each, for looking at
ground w=110 d=50 h=3
sea h=2
tree x=10 y=30
pine x=20 y=30
sapling x=28 y=30
rock x=36 y=30
bench x=44 y=30
lamp x=50 y=30
post x=54 y=30
stairs x=60 y=30
bridge x=68 y=30
gate x=80 y=30
house x=14 y=16
tower x=32 y=16
stage x=50 y=16
kiosk x=66 y=16
hill x=94 y=22 r=10 h=8
)~~~"
