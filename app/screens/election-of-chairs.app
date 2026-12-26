app election-of-chairs
about Live election night for chairs.
size 70
colours bright yellow on blue
let stool = 0
let pew = 0
let recliner = 0
let beanbag = 0
let winner = ""
let n = 1
let slide = 60
let list news = "Ottoman refuses to concede it is not a chair", "Turnout high among dining sets", "Deckchair folds under questioning", "Exit poll: everyone sat down", "Throne says it is above all this"
colour bright white on red
head ★ CHAIR DECISION NIGHT ★ LIVE ★ FIRST TO 100 ★
colour
gap
colour bright yellow on red
box STOOL  {stool}
meter stool of 100
end
colour bright white on blue
box PEW  {pew}
meter pew of 100
end
colour blue on yellow
box RECLINER  {recliner}
meter recliner of 100
end
colour bright white on red
box BEANBAG  {beanbag}
meter beanbag of 100
end
colour black on bright yellow
foot NEWS ► {pad(item(news, n), -slide)}
colour
if winner != ""
at centre 56
colour bright yellow on red
box DECLARATION
big WINNER
big {upper(winner)}
centre WINNER {winner}
end
colour
end
every 0.7 if winner == "" : stool = min(100, stool + random(1, 6)) if winner == ""; winner = "Stool" if stool == 100 and winner == ""; pew = min(100, pew + random(1, 6)) if winner == ""; winner = "Pew" if pew == 100 and winner == ""; recliner = min(100, recliner + random(1, 6)) if winner == ""; winner = "Recliner" if recliner == 100 and winner == ""; beanbag = min(100, beanbag + random(1, 6)) if winner == ""; winner = "Beanbag" if beanbag == 100 and winner == ""
every 0.15 : slide = slide - 1; n = n % count(news) + 1 if slide < len(item(news, n)); slide = 60 if slide < len(item(news, n))
