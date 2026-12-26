app whale-top
about A monitor for one whale.
size full
colours grey on black
let paused = 0
let air = 12
let filling = 0
let krill = 0
let list beats = "8", "20", "9"
let list songs = "Low Moan | 1200 | wistful", "Click Waltz | 40 | hungry", "The Long Oooo | 3000 | homesick", "Barnacle Blues | 7 | itchy"
colour black on bright cyan
head whale-top  ·  WHALE 01 "Doreen"  ·  {clock()}
colour
row
colour bright red
box Heart
chart beats 8
text ♥ thump
end
colour bright cyan
box Lungs
meter air of 12
if filling
colour black on bright yellow
text BREATHE
colour bright cyan
else
text holding
end
end
colour
end
row 30 *
colour bright magenta
box Krill
big {krill}
text krill swallowed
end
colour bright green
box Songs
table songs 4 Song, Miles, Mood
end
colour
end
colour black on grey
foot p pause
colour
if paused
at centre 40
colour black on bright yellow
box
big PAUSED
centre PAUSED  ·  p to carry on
end
colour
end
every 1 if paused == 0 : add beats random(3, 30); limit beats 30
every 1 if paused == 0 : air = min(12, air + 4) if filling == 1; air = max(0, air - 1) if filling == 0; filling = 1 if air == 0; filling = 0 if air == 12
every 0.5 if paused == 0 : krill = krill + random(1, 9)
key p : paused = 1 - paused
