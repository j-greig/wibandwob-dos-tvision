"""A waltz for the long way home: once round a very small world."""
from band import VX, Tune, finish

tn = Tune(bpm=126)
CH = [("G", "G2", "B3 D4"), ("Em7", "E2", "G3 D4"), ("C", "C2", "G3 E4"), ("D7", "D2", "A3 C4")]


def bars(b, n, tune=True, drum=False):
    for k in range(n):
        name, low, (x, y) = *CH[k // 2 % 4][:2], CH[k // 2 % 4][2].split()
        at = b + 3 * k
        tn.seq("bass", f"{low} . .", at=at, step=1, wave="tri", vol=.55)
        for p in (x, y):
            tn.seq("pah", f". {p} {p}", at=at, step=1, wave="pulse25", vol=.10, gate=.35)
        if drum:
            tn.hit("noise", tn.t(at + 1), vol=.06)
            tn.hit("noise", tn.t(at + 2), vol=.05)
        if tune:
            tn.seq("lead", ["D5 - B4", "G4 - -", "E5 - D5", "B4 - -", "C5 - E5", "G5 - -", "F#5 - E5", "D5 - -"][k % 8], at=at, step=1, wave="tri", vol=.16)


VX.phrase(tn, 3, "let's go home", "D4 C4 B3", [1, 1, 2])
VX.speak(tn, 8, "it is behind us. it is one step.", rate=170)
VX.phrase(tn, 16.5, "no. the long way", "E4 B3 D4 C4", [2, .75, 1.25, 2])
bars(24, 16)
VX.phrase(tn, 30, "the long way round, the long way round", "B3 D4 D4 E4 D4 B3 D4 C4", [1, 2, 1, 2.5, .5, 2, 1, 3])
VX.phrase(tn, 48, "it's dark on this side, it's dark on this side", "A3 B3 B3 C4 D4 A3 B3 B3 A3 G3", [.5, 1.5, .5, .5, 3, .5, 1.5, .5, .5, 3])
VX.speak(tn, 64, "that is only the back.", rate=165)
bars(72, 5, drum=True)
VX.phrase(tn, 73, "I can see our house", "D4 D4 E4 D4 B3", [1, .5, 1.5, 1, 3])
VX.speak(tn, 88, "one hundred steps.", rate=150)      # the band has stopped
VX.phrase(tn, 94, "again", "B3 D4", [1, 3])
tn.chord("pad", "G", 97, 6, octave=3, wave="tri", vol=.13)
tn.seq("lead", "G5 D5 B4 G4", at=97, step=1, wave="tri", vol=.16)
finish(tn, 50.0)
