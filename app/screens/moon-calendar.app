app moon-calendar
about A month of thirty days on the moon.
size 80
colours yellow on magenta
let d = 1
part day n
button {if(d == $n, "*$n", "$n")} : d = $n
end
colour bright white on blue
head ☼ THE MOON CALENDAR · month of Crumble ☼
colour
row 54 *
box Month
colour bright cyan
row
text Mo
text Tu
text We
text Th
text Fr
text Sa
text Su
end
colour black on bright yellow
row
gap
gap
use day 1
use day 2
use day 3
use day 4
use day 5
end
row
use day 6
use day 7
use day 8
use day 9
use day 10
use day 11
use day 12
end
row
use day 13
use day 14
use day 15
use day 16
use day 17
use day 18
use day 19
end
row
use day 20
use day 21
use day 22
use day 23
use day 24
use day 25
use day 26
end
row
use day 27
use day 28
use day 29
use day 30
gap
gap
gap
end
colour
end
colour black on bright green
box The day
big {d}
line
text {if(d == 13, "Do not iron", "Nothing. Lovely.")}
gap
button ◄ Day before : d = max(1, d - 1)
button Day after ► : d = min(30, d + 1)
end
colour
end
