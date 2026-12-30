"""Cuts the filmed pictures (tests/film.mjs) into the entry's video, silent, with the words to say along the bottom.

Usage: python3 tests/cut.py FOLDER OUT.mp4     FOLDER holds tools/, club/ and ready/
"""
import json, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FOLDER, OUT = Path(sys.argv[1]), sys.argv[2]
W, H, BAR = 1920, 1080, 130
FACE = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
TOP, LOW, LINK = (0, 0, 1920, 950), (0, 130, 1920, 1080), (0, 180, 1350, 848)
shots = {d.name: json.loads((d / "times.json").read_text()) for d in FOLDER.iterdir() if (d / "times.json").exists()}
T, C, R = (shots[k]["marks"] for k in ("tools", "club", "ready"))
apps = [(R[f"card {i}"] - 1.9, R[f"card {i}"] - 0.2) for i in (2, 1, 3, 4, 5)]

# What is said, then its pieces: film, from, to, times faster, part of the picture.
CUT = [
    ("Every club and cake stall runs on a bit of paper and somebody's memory. Nobody's going to build them an app.", [("paper", 0, 8, 1, None)]),
    ("This is Small Tools. You type the app you want. I'd like a sign-up sheet for our walk, with twelve places.", [("tools", T["open"] - 0.5, T["asked"], 0.65, TOP)]),
    ("An AI called Wib builds it, right here on the page.", [("tools", T["asked"], T["built"] + 1.7, 1, TOP)]),
    ("A second AI, Wob, tests it. Wob only knows what I asked for, uses it like a person would, and tells me if it works.",
     [("tools", T["built"] + 1.7, T["tested"], (T["tested"] - T["built"] - 1.7) / 7, TOP), ("tools", T["tested"], T["use"], 1.3, LOW)]),
    ("So now I can use it. I can save it, or send somebody the link.", [("tools", T["use"], T["used"], 2.4, TOP), ("tools", T["used"], T["end"] - 1.5, 1.4, TOP)]),
    ("This is a different website, a walking club. Its assistant knows the walks, but it can't build apps.", [("club", C["open"] - 0.8, C["card"], 1, TOP)]),
    ("So it asks ours. I say yes, and back comes a sheet for that walk, with the right number of places.",
     [("club", C["card"], C["allowed"], 1.3, LINK), ("club", C["allowed"], C["link"], (C["link"] - C["allowed"]) / 2, LINK), ("club", C["link"], C["link"] + 3, 1.2, LINK), ("club", C["opened"], C["opened"] + 4, 1, TOP)]),
    ("Any site could offer its visitors an app like this: a swimming club its lap counter, a cake stall its till.", [("ready", a, b, 1, TOP) for a, b in apps]),
    ("Small Tools. Type the app you want, and use it a minute later.", [("end", 0, 6, 1, None)]),
]


def card(kind):
    im = Image.new("RGB", (W, H - BAR), "#ffffff" if kind == "paper" else "#0000aa")
    d = ImageDraw.Draw(im)
    if kind == "paper":
        lines = ["CAKE STALL", "", "cake     |||| |||| ||", "tea      |||| |", "owes us  Mo (2 teas?)", "", "who has the float: ask Jean"]
        for i, l in enumerate(lines):
            d.text((430, 170 + i * 88), l, font=ImageFont.truetype(MONO, 62), fill="#111111")
            d.line((330, 250 + i * 88, 1590, 250 + i * 88), fill="#b8c8e8", width=3)
        d.line((385, 90, 385, 870), fill="#e89090", width=3)
    else:
        d.text((W / 2, 330), "Small Tools", font=ImageFont.truetype(FACE, 150), fill="#ffff55", anchor="mm")
        d.text((W / 2, 520), "smalltools.wibandwob.com", font=ImageFont.truetype(FACE, 64), fill="#ffffff", anchor="mm")
        d.text((W / 2, 660), "by Wib&Wob and James Greig", font=ImageFont.truetype(FACE, 38), fill="#ffffff", anchor="mm")
    return im


def lines_of(d, words, font):
    out, line = [], ""
    for w in words.split():
        if line and d.textlength(f"{line} {w}", font=font) > W - 160:
            out.append(line); line = w
        else:
            line = f"{line} {w}".strip()
    return out + [line]


def dress(picture, words, faster):
    im = Image.new("RGB", (W, H), "#000000")
    im.paste(picture, (0, 0))
    d = ImageDraw.Draw(im)
    font = ImageFont.truetype(FACE, 36)
    rows = lines_of(d, words, font)
    for i, l in enumerate(rows):
        d.text((W / 2, H - BAR / 2 + (i - (len(rows) - 1) / 2) * 48), l, font=font, fill="#ffffff", anchor="mm")
    if faster >= 1.8:
        d.rectangle((W - 330, 20, W - 20, 74), fill="#000000")
        d.text((W - 175, 47), f"{faster:.0f} times faster", font=ImageFont.truetype(FACE, 28), fill="#ffff55", anchor="mm")
    return im


work, listed, clock = Path(tempfile.mkdtemp()), [], 0.0
for words, pieces in CUT:
    began = clock
    for film, a, b, faster, part in pieces:
        if part is None:
            seen = [(card(film), b - a)]
        else:
            frames = shots[film]["frames"]
            first = max([i for i, (_, t) in enumerate(frames) if t <= a], default=0)
            chosen = [(n, max(t, a)) for n, t in frames[first:] if t < b]
            ends = [t for _, t in chosen[1:]] + [b]
            seen = [(FOLDER / film / n, (e - t) / faster) for (n, t), e in zip(chosen, ends)]
        for picture, lasts in seen:
            if isinstance(picture, Path):
                picture = Image.open(picture).convert("RGB").crop(part).resize((W, H - BAR), Image.BICUBIC if part == LINK else Image.NEAREST)
            name = work / f"{len(listed):05d}.jpg"
            dress(picture, words, faster).save(name, quality=93)
            listed.append(f"file '{name}'\nduration {lasts:.4f}")
            clock += lasts
    print(f"{began:5.1f} to {clock:5.1f}  {words}")
listed.append(listed[-1].split("\n")[0])
(work / "list.txt").write_text("\n".join(listed))
subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", work / "list.txt", "-vf", "fps=30,format=yuv420p", "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-movflags", "+faststart", "-t", f"{clock:.2f}", OUT], check=True)
