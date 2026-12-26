app Bread clock
about A clock for bread
size 62
colours yellow on brown
let sour = 0
let rolls = 0
let bun = 0
every 0.1 : bun = min(20, bun + 1); rolls = min(60, rolls + 1); sour = min(150, sour + 1)
head THE BREAD CLOCK
gap
big {clock()}
gap
row 14 * 8
text Sourdough
meter sour of 150
text {if(sour >= 150, "out", "in")}
end
row 14 * 8
text Rolls
meter rolls of 60
text {if(rolls >= 60, "out", "in")}
end
row 14 * 8
text A Bun
meter bun of 20
text {if(bun >= 20, "out", "in")}
end
gap
button New batch : sour = 0; rolls = 0; bun = 0
foot Do not open the oven to look
