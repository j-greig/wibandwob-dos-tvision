"""The bridge that is a sentence. The band stops for each word: it is said, it flies, it lands on a drum and a chord."""
from band import VX, Tune, finish

tn = Tune(bpm=88)
CH = ["D", "Bm7", "G", "A"]
LOW = ["D2", "B1", "G1", "A1"]
FLY = .45                                           # seconds from the mouth to the gap, as app/land/words.cpp has it


def bar(b, k, soft=False):
    tn.chord("pad", CH[k % 4], b, 4, octave=3, wave="tri", vol=.10)
    tn.seq("bass", f"{LOW[k % 4]} - . {LOW[k % 4]}" if not soft else f"{LOW[k % 4]} - - -", at=b, step=1, wave="tri", vol=.55)
    if not soft:
        tn.arp(CH[k % 4], at=b, bars=1, step=.5, octave=4, vol=.13)


def lands(b, word, note, rate=150, loud=1.0):
    VX.speak(tn, b, word, rate=rate, vol=loud)
    t = tn.vox[-1]["t0"] + FLY
    tn.hit("thud", t, vol=.9)
    tn.hit("noise", t, vol=.10)
    tn.note("pluck", t, 1.4, note, wave="tri", vol=.32, d=.6, s=.15)
    tn.note("bass", t, .9, "D2", wave="tri", vol=.5, d=.5, s=.2)


bar(0, 0, soft=True)
VX.speak(tn, 4.5, "there is no bridge.", rate=160)
VX.phrase(tn, 9, "then say one", "D4 E4 B3", [1, 1, 2.5])
for k, (word, note) in enumerate(zip(("it", "will", "hold", "us", "both"), ("D4", "F#4", "A4", "B4", "D5"))):
    lands(14 + 2 * k, word, note)
for k in range(4):
    bar(26 + 4 * k, k)
tn.drums("k...h...s..kh...", at=26, bars=4, vol=.5)
VX.phrase(tn, 28, "it will hold us, it will hold us", "A3 B3 D4 C#4 A3 B3 E4 D4", [.5, .5, 1.5, 1.5, .5, .5, 1.5, 2])
VX.phrase(tn, 42, "both?", "C#4", [1.5])      # everything stops
tn.note("fall", tn.t(43.5), 1.0, "A4", wave="tri", vol=.22, slide=70.0)
lands(47.5, "both!", "D5", rate=130, loud=1.15)
for k in range(4):
    bar(50 + 4 * k, k)
tn.drums("k...h...s..kh...", at=50, bars=4, vol=.55)
VX.phrase(tn, 51.5, "both of us, both of us", "D4 E4 D4 B3 C#4 D4", [1.5, .5, 2, 1.5, .5, 3])
VX.speak(tn, 68, "now nobody say anything.", rate=155)
finish(tn, 52.0)
