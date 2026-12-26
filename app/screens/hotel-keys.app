app hotel-keys
about The key rack behind the desk.
size 64
colours yellow on brown
let k1 = 0
let k2 = 0
let k3 = 1
let k4 = 0
let k5 = 0
let k6 = 0
let k7 = 0
let k8 = 1
let k9 = 0
let k10 = 0
let k11 = 0
let k12 = 0
part room n
if k$n == 1
colour bright white on red
box Room $n
centre out
button Key $n : k$n = 0
end
colour
else
colour black on green
box Room $n
centre in
button Key $n : k$n = 1
end
colour
end
end
colour black on bright yellow
head ♦ HOTEL MARGINAL ♦ please leave your key
colour
row
use room 1
use room 2
use room 3
use room 4
end
row
use room 5
use room 6
use room 7
use room 8
end
row
use room 9
use room 10
use room 11
use room 12
end
gap
button All back : k1 = 0; k2 = 0; k3 = 0; k4 = 0; k5 = 0; k6 = 0; k7 = 0; k8 = 0; k9 = 0; k10 = 0; k11 = 0; k12 = 0
foot {k1 + k2 + k3 + k4 + k5 + k6 + k7 + k8 + k9 + k10 + k11 + k12} out
