app Lighthouse
about A lighthouse keeper's panel
size 70
colours blues
list waves = "2", "3", "5", "6", "7", "6", "5", "3", "2", "1"
list tide = "2", "3", "5", "6", "7", "6", "5", "3", "2", "1", "2", "3"
let lamp = "on"
let beam = "======"
let ships = 4
let t = 2
every 1 : lamp = if(lamp == "on", "off", "on"); beam = if(lamp == "on", "======", "      "); t = t + 1; add tide item(waves, t % 10 + 1); limit tide 24
every 4 : ships = random(1, 9)
head THE LIGHT ON GANNET ROCK
row 30 *
box Tower
art
           _
          /_\
  {beam} |(O)| {beam}
          ===
          | |
          |_|
         /   \
         |[] |
        /     \
   ~^~~/_______\~~^~
  ~~^~~~~^~~~~~^~~~~~
end
end
box Readings
text Lamp: {lamp}
text Ships: {ships}
gap
box Tide
chart tide 7
end
button Ring bell : say "3 ships looked up"
end
end
foot Trim the wick. Count the ships.
