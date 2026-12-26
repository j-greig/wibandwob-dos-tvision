app lawn-green
about Setup for installing a lawn.
size 72 20
colours black on bright green
let p = 0
let on = 0
colour white on green
head LAWNSOFT SETUP v1.0
colour black on bright green
gap
colour blue on bright cyan
box INSTALL YOUR LAWN
centre {if(p >= 100, "Lawn installed. Keep off.", if(on, "Unpacking " + if(p < 25, "SOIL.DAT", if(p < 50, "SEEDS.PAK", if(p < 75, "BLADES.BIN", "DAISIES.DLL"))), "Press Install to begin."))}
gap
colour bright green on green
meter p of 100
colour blue on bright cyan
centre {p}%
gap
colour white on blue
button Install : on = 1 if p < 100
colour blue on bright cyan
end
colour black on bright green
art
  \|/  ,  \|/ ,  \|/  ,  \|/  ,  \|/ ,  \|/  ,  \|/  ,  \|/ ,  \|/
 \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|// | \\|//
end
foot Do not switch off your garden.
every 0.3 if on and p < 100 : p = p + 5
