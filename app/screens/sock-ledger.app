app Sock ledger
about A sock stock ledger like an old spreadsheet
size 60
colours grey on blue
list socks = "Stripy | 3 | 2", "Grey | 1 | 1", "Walking | 0 | 4"
let had = 0
menu File
item Burn everything : clear socks
end
menu Sort
item By name : had = count(socks); clear socks; add socks "Grey | 1 | 1" if had > 0; add socks "Stripy | 3 | 2" if had > 0; add socks "Walking | 0 | 4" if had > 0
item Stripy first : had = count(socks); clear socks; add socks "Stripy | 3 | 2" if had > 0; add socks "Grey | 1 | 1" if had > 0; add socks "Walking | 0 | 4" if had > 0
end
head SOCKS.WK1
box A1: SOCK STOCK
table socks 6 Sock, Left, Right
line
text Odd socks: {total(socks, abs(c2 - c3))}
end
foot READY
