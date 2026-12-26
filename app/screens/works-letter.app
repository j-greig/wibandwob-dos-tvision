app works-letter
about A word processor that teaches you to write a complaint.
size 76 22
colours white on blue
let step = 1
colour black on cyan
menu File
item New letter : clear body
item Post : say "Post it in the sea"
end
menu Edit
item Clear page : clear body
end
menu Help
item Help : say "Be firm. Be brief. Be wet."
end
head COMPLAINT.LET
colour white on blue
box PAGE
text Dear Sea,
gap
field body > : focus body
gap
gap
gap
gap
gap
end
colour black on cyan
box LESSON - Step {step} of 4
if step == 1
text Greet the offender by name. You have. Now breathe.
end
if step == 2
text Say what happened. Which wave, which shoe, what hour.
end
if step == 3
text Say what you want. A dry sock is not too much.
end
if step == 4
text Post it in the sea.
end
button Back : step = max(1, step - 1)
button Next : step = min(4, step + 1)
end
