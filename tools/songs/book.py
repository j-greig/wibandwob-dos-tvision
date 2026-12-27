"""A music box for a book that stands up when it is read. It winds down when the book shuts."""
from band import VX, Tune, finish

tn = Tune(bpm=76)
CH = ["F", "Dm7", "Bb", "C"]


def box(b, n, vol=.2):
    for k in range(n):
        name = CH[k % 4]
        tn.arp(name, at=b + 4 * k, bars=1, step=.5, octave=5, wave="sine", vol=vol, pattern="updown", d=.25, s=.12)
        tn.seq("bass", {"F": "F2", "Dm7": "D2", "Bb": "Bb1", "C": "C2"}[name] + " - . .", at=b + 4 * k, step=1, wave="tri", vol=.4)


def page(b, words, rate=150):
    """Wob reads, and what is read stands up."""
    VX.speak(tn, b, words, rate=rate)
    t = tn.vox[-1]["t1"]
    tn.hit("thud", t, vol=.35)
    tn.hit("coin", t + .02, note="F5", vol=.12)


tn.seq("low", "F2 - - -", at=0, step=1, wave="tri", vol=.3)
tn.hit("noise", tn.t(2.2), vol=.12)
box(3, 6)
VX.speak(tn, 9.5, "page one.", rate=150)
page(12, "a tree.")
page(14, "another tree.")
page(16.5, "a bush, for balance.")
VX.phrase(tn, 20, "and us", "C4 F4", [1, 2.5])
VX.phrase(tn, 24, "it stands up when we look", "A3 C4 D4 C4 A3 C4", [.5, 1, .5, .5, .5, 2.5])
VX.speak(tn, 30.5, "and when we don't?", rate=160)
box(27, 2, .12)
VX.phrase(tn, 35, "read it again", "C4 A3 G3 F3", [1, .5, .5, 2.5])
tn.hit("thud", tn.t(41.5), vol=.8)
VX.speak(tn, 43.5, "page one.", rate=150)            # in the dark, inside
finish(tn, 38.0)
