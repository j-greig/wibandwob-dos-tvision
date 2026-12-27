app The night exchange
about Calls from things that cannot talk. Choose a call, then who should take it.
size 80
colours amber
let who = 1
let live = 0
let rings = 0
list calls = "THE MOON | I have been full for two nights and nobody has said anything. | you were BEAUTIFUL. we went shy. | You were 98.6 percent. We did not like to say. | i thought you were the lid of a tin.", "A TUESDAY | Do people look past me, or is it me? | somebody fell in love on you once. they never said which one. | You are one seventh of everything that ever happened. | i thought you were thursday.", "THE SOUP | I am going cold and I don't want to make a fuss. | MAKE A FUSS. steam a little. | You have eleven minutes. I am bringing a spoon. | what kind.", "THE GAP UNDER THE DOOR | They all ask who is at the door. Nobody asks me. | what's it like, being where the light gets in? | Nine millimetres. I have always respected it. | we speak every night.", "LAST YEAR | Did I leave anything behind? | yes. we're wearing it. | One glove, four photographs, a habit of looking up. | you can't come back in. i don't make the rules. i do.", "ONE SOCK | Has the other one called? | not yet. i'll stay on the line with you. | It is on line two, asking the same. Connecting you. | it's under me."
let list talk
calc c = at(calls)
calc from = 6 + (c - 1) * 13
calc to = 11 + (who - 1) * 26
calc lo = min(from, to)
calc hi = max(from, to)
head ☎  THE NIGHT EXCHANGE   ·   calls from things that cannot talk   ·   {clock()}
box THE BOARD
art
    {if(c == 1, "◉", "○")}            {if(c == 2, "◉", "○")}            {if(c == 3, "◉", "○")}            {if(c == 4, "◉", "○")}            {if(c == 5, "◉", "○")}            {if(c == 6, "◉", "○")}
   moon       tuesday       soup        the gap     last year       sock
end
colour {if(live, "bright yellow on black", "dark grey on black")}
art
{repeat(" ", from - 2)}{if(from == to, "┃", "┃")}
{repeat(" ", lo - 2)}{if(from < to, "┗", if(from > to, "┏", "┃"))}{repeat("━", max(0, hi - lo - 1))}{if(from < to, "┓", if(from > to, "┛", ""))}
{repeat(" ", to - 2)}┃
end
colour
art
         {if(who == 1 and live, "◉", "○")}                         {if(who == 2 and live, "◉", "○")}                         {if(who == 3 and live, "◉", "○")}
        WIB                       WOB                    SCRAMBLE
end
end
row 30 *
box WAITING
show calls 6 : live = 0
gap
button Wib : who = 1; do through
button Wob : who = 2; do through
button Scramble : who = 3; do through
end
box ON THE LINE
tint WIB: bright magenta
tint WOB: bright yellow
tint SCRAMBLE: bright cyan
feed talk 11
end
end
foot up, down: a call  ·  1 Wib  ·  2 Wob  ·  3 Scramble  ·  {plural(rings, "call")} taken
do through : live = 1; rings = rings + 1; add talk cell(calls, c, 1) + ": " + cell(calls, c, 2); after 1.4 do answer
do answer : add talk "  " + if(who == 1, "WIB: ", if(who == 2, "WOB: ", "SCRAMBLE: ")) + cell(calls, c, who + 2)
key 1 : who = 1; do through
key 2 : who = 2; do through
key 3 : who = 3; do through
