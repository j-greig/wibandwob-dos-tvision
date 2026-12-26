app git-of-grudges
about Version control for grudges.
size 90 20
colours grey on black
list grudges = "Borrowed the good pan | Mo | Tuesday | left it greasy | returned it scrubbed", "Said 'fine' | Ash | Sunday | meant not fine | said what was meant", "Ate my leftovers | Kit | March | ate the dumplings | left a note and dumplings"
let forgiven = 0
head git log --grudges
row 34 *
box BRANCH: grudges
show grudges 8
end
box DIFF
if count(grudges) > 0
colour yellow
text commit: {cell(grudges, at(grudges), 1)}
colour
text who: {cell(grudges, at(grudges), 2)}
text when: {cell(grudges, at(grudges), 3)}
gap
colour bright red
text - {cell(grudges, at(grudges), 4)}
colour bright green
text + {cell(grudges, at(grudges), 5)}
colour
else
text Nothing to resent. Working tree clean.
end
end
end
foot f = forgive   {forgiven} forgiven
key f : forgiven = forgiven + 1; drop grudges if count(grudges) > 0
