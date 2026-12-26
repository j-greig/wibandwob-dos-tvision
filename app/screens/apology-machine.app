app Apology machine
about Apologies made out of parts
size 90
colours red on yellow
list whats = "the soup", "the noise", "your hat"
list whys = "a gull advised me", "I was a bit early", "the moon was loud"
list nexts = "I will knock", "I will use a bowl", "I will be a chair"
let a = "..."
let b = "..."
let c = "..."
head THE APOLOGY MACHINE  Mk III
row
box Sorry for
show whats 4 : a = chosen(whats)
end
box Because
show whys 4 : b = chosen(whys)
end
box Next time
show nexts 4 : c = chosen(nexts)
end
end
box Your apology
text I am sorry for {a},
text because {b}.
text Next time {c}.
end
button Send it : say "Accepted, barely"
foot ☼ all apologies final
