app the-lift
about Five floors, one lift, one Wib.
size 34
colours bright cyan on blue
let f = 1
let dest = 1
let wait = 2
let moving = 0
colour black on bright magenta
head WIB TOWERS
colour
art
         _/\_
   ┌──────────────────┐
   │   {if(f == 5, "┌─◕‿◕─┐", if(f < 5, "   ╎   ", "       "))}   ☼    │
   │ 5 {if(f == 5, "│ Wib │", if(f < 5, "   ╎   ", "       "))}        │
   ╞═══{if(f == 5, "└─────┘", "═══════")}════════╡
   │   {if(f == 4, "┌─◕‿◕─┐", if(f < 4, "   ╎   ", "       "))}     ▄▟ │
   │ 4 {if(f == 4, "│ Wib │", if(f < 4, "   ╎   ", "       "))}   ▄▟██ │
   ╞═══{if(f == 4, "└─────┘", "═══════")}════════╡
   │   {if(f == 3, "┌─◕‿◕─┐", if(f < 3, "   ╎   ", "       "))}  ┌─┐   │
   │ 3 {if(f == 3, "│ Wib │", if(f < 3, "   ╎   ", "       "))}  └─┘   │
   ╞═══{if(f == 3, "└─────┘", "═══════")}════════╡
   │   {if(f == 2, "┌─◕‿◕─┐", if(f < 2, "   ╎   ", "       "))}   ♣    │
   │ 2 {if(f == 2, "│ Wib │", if(f < 2, "   ╎   ", "       "))}   ▀    │
   ╞═══{if(f == 2, "└─────┘", "═══════")}════════╡
   │   {if(f == 1, "┌─◕‿◕─┐", "       ")}  ╔═╗   │
   │ 1 {if(f == 1, "│ Wib │", "       ")}  ║•║   │
   ╧═══{if(f == 1, "└─────┘", "═══════")}════════╧
end
colour bright yellow
centre Floor {f}
if f == 4
centre This one is all stairs
end
colour black on cyan
button 1 : dest = 1; wait = 0
button 2 : dest = 2; wait = 0
button 3 : dest = 3; wait = 0
button 4 : dest = 4; wait = 0
button 5 : dest = 5; wait = 0
colour
every 1 : moving = wait == 0; f = f + 1 if moving and f < dest; f = f - 1 if moving and f > dest; wait = wait - 1 if wait > 0; dest = random(1, 5) if moving == 0 and wait == 0; wait = 3 if moving and f == dest
