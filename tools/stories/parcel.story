---
title: Parcel
about: Two small rooms and a note. A parcel hops across one, jumps the gap, is pushed by the note window, and the view pans after it.
sock: /tmp/wibwob_pan.sock
floor: 12
---

== stage ==
window left   at=2,1   size=40x16 text=room.txt
window right  at=60,6  size=40x16 text=room.txt
window note   at=46,20 size=14x5  text=parcel.txt title=NOTE

cast box rest=parcel.txt speed=12

== timeline ==
camera home ms=10
slide note home ms=10
box put left 2 floor
wait 1
box: this way up.
box hop right
box jump right 2 floor arc=5
box hop 20
box fly 34 21 arc=3
box: the note is in my way. so am i.
slide note 30 0 ms=2000 with=box | camera 20 0 ms=2000
box: delivered.
wait 1.5
camera home ms=1200
