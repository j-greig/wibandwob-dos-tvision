app opinionated-lift
about The Lift, with Wib and Wob in it.
size 56
colours white on black
let f = 1
let dest = 1
colour black on white
head THE LIFT
colour
colour black on cyan
box
row 13 7 *
button Roof : dest = 1
text {if(f == 1, "W&W", "")}
art
   *     .      *       .
      .      )      *
  _/\_____/\__[]______
end
end
end
colour
colour white on magenta
box
row 13 7 *
button Library : dest = 2
text {if(f == 2, "W&W", "")}
art
▌█▐▌▌█▐▐█▌▌▐█▌▐▌█▐▌▌
▌█▐▌▌█▐▐█▌▌▐█▌▐▌█▐▌▌
▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀
end
end
end
colour
colour black on brown
box
row 13 7 *
button Kitchen : dest = 3
text {if(f == 3, "W&W", "")}
art
   ( (        ¤   ¤
  |===|__    (soup)
──┴───┴──────────────
end
end
end
colour
colour white on blue
box
row 13 7 *
button Moat : dest = 4
text {if(f == 4, "W&W", "")}
art
  ~      ~        ~
~~≈≈~~~≈≈~~><>~≈≈~~~
≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
end
end
end
colour
every 1 : f = f + if(f < dest, 1, if(f > dest, -1, 0))
colour black on white
foot {if(f == 4, "Wob: this floor is mostly water", "Press a floor")}
