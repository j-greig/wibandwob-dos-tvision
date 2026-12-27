"""A slow street in a minor key. The bass line climbs when the road does."""
from band import VX, Tune, finish

tn = Tune(bpm=92, swing=.3)
RUN = ["A1 . E2 A2 . G2 E2 .", "F1 . C2 F2 . E2 C2 .", "D2 . A2 D3 . C3 A2 .", "E2 . B2 E3 . D3 B2 ."]


def bars(b, n, drum=True, keys=True):
    for k in range(n):
        tn.seq("bass", RUN[k % 4], at=b + 4 * k, step=.5, wave="tri", vol=.6)
        if keys:
            for off in (1, 3):
                tn.chord("stab", ["Am7", "Fmaj7", "Dm7", "Em7"][k % 4], b + 4 * k + off + .5, .4, octave=3, wave="pulse25", vol=.06)
    if drum:
        tn.drums("k..h..s.k.h...s.h", at=b, bars=n, vol=.6)


bars(0, 1, drum=False, keys=False)
tn.note("rise", tn.t(4), tn.t(12), 33, wave="saw", vol=.10, slide=132.0, a=2.0)      # the road goes up
for k, n in enumerate(["A3", "C4", "E4", "A4", "C5", "E5", "A5"]):
    tn.hit("blip", tn.t(5 + k * 1.5), note=n, vol=.12)
VX.speak(tn, 10.5, "the road has gone up.", rate=165)
bars(16, 6)
VX.phrase(tn, 17, "then we go up", "A3 C4 D4 E4", [.5, 1, .5, 3])
VX.speak(tn, 24, "which way is down?", rate=165)
VX.phrase(tn, 28.5, "wherever I put my feet", "E4 D4 C4 D4 C4 A3 C4", [.5, 1, .5, .5, .5, .5, 3])
VX.speak(tn, 36, "I can see our house. it is above us.", rate=165)
VX.speak(tn, 44, "or we are above it.", rate=150)     # the band has stopped
tn.chord("pad", "Am7", 48, 6, octave=3, wave="tri", vol=.12)
tn.seq("bass", "A1 - - - - -", at=48, step=1, wave="tri", vol=.5)
VX.phrase(tn, 48.5, "hello", "C4 E4", [1, 3.5])
finish(tn, 36.0)
