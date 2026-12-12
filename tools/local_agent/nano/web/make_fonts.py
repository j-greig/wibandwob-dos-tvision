"""Pack the 16 FIGlet fonts the nano DSL names into fonts.json (printable ASCII only), for the browser demo.
    python3 make_fonts.py   (reads the fonts from `figlet -I2`)"""
import json, subprocess
FONTS = ["standard", "slant", "small", "big", "banner", "block", "bubble", "digital", "lean", "mini", "script",
         "shadow", "smslant", "doom", "larry3d", "starwars"]
d = subprocess.run(["figlet", "-I2"], capture_output=True, text=True).stdout.strip()
out = {}
for f in FONTS:
    lines = open(f"{d}/{f}.flf", encoding="latin-1").read().split("\n")
    h = lines[0].split()
    hard, height, comments = h[0][5], int(h[1]), int(h[5])
    i = 1 + comments
    glyphs = []
    for _ in range(95):
        rows = lines[i:i + height]; i += height
        end = rows[-1].rstrip()[-1]
        glyphs.append([r.rstrip().rstrip(end).replace(hard, " ") for r in rows])
    out[f] = {"h": height, "g": glyphs}
json.dump(out, open("fonts.json", "w"), separators=(",", ":"))
