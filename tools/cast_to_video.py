#!/usr/bin/env python3
# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10.4.0", "numpy"]
# ///
"""Turns a cast the desk filmed of itself (desk_record, mosh_record cast=) into an mp4 or stills.

    uv run tools/cast_to_video.py film.cast -o film.mp4 [--audio sound.wav] [--fps 25] [--scale 2]
    uv run tools/cast_to_video.py film.cast --stills 0,12.5,60 -o shot.png      # shot-00.0.png ...

Reads the rows WibWob-DOS writes (each addressed by its line). A cast of a shell needs a terminal instead.
Cells are 8x16 times --scale, drawn at that size, never enlarged afterwards. Needs ffmpeg for mp4.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from ansi_to_png import DEF_BG, DEF_FG, FONT_CANDIDATES, cw, parse

ROW = re.compile(r"\x1b\[(\d+);1H")


class Painter:
    def __init__(self, scale):
        self.w, self.h = 8 * scale, 16 * scale
        self.faces = [ImageFont.truetype(str(p), self.h) for p in FONT_CANDIDATES if p.exists()]
        self.masks = {}

    def mask(self, ch):
        if ch not in self.masks:
            face = next((f for f in self.faces if f.getmask(ch).getbbox()), self.faces[0])
            im = Image.new("L", (self.w * cw(ch), self.h))
            ImageDraw.Draw(im).text((0, 0), ch, font=face, fill=255)
            self.masks[ch] = np.asarray(im)[:, :, None] > 127
        return self.masks[ch]

    def row(self, cells, cols):
        out = np.empty((self.h, cols * self.w, 3), np.uint8)
        cells = (cells + [(" ", DEF_FG, DEF_BG)] * cols)[:cols]
        for x, (ch, fg, bg) in enumerate(cells):
            if ch == "":
                continue
            m = self.mask(ch)
            x0 = x * self.w
            part = out[:, x0:x0 + m.shape[1]]
            part[:] = np.where(m[:, :part.shape[1]], np.uint8(fg), np.uint8(bg))
        return out


def frames(path, fps, scale):
    """Yields (seconds, picture): the same array, changed in place."""
    with open(path) as f:
        head = json.loads(f.readline())
        events = [e for e in map(json.loads, f) if e[1] == "o"]
    cols, rows = head["width"], head["height"]
    paint = Painter(scale)
    picture = np.zeros((rows * paint.h, cols * paint.w, 3), np.uint8)
    i, n = 0, 0
    while i < len(events) or n / fps <= events[-1][0]:
        t = n / fps
        while i < len(events) and events[i][0] <= t + 1e-6:
            parts = ROW.split(events[i][2])
            for y, text in zip(parts[1::2], parts[2::2]):
                y = int(y) - 1
                picture[y * paint.h:(y + 1) * paint.h] = paint.row((parse(text) or [[]])[0], cols)
            i += 1
        yield t, picture
        n += 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cast")
    ap.add_argument("-o", "--out", required=True)
    ap.add_argument("--audio")
    ap.add_argument("--fps", type=int, default=25)
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--stills", help="seconds, separated by commas")
    a = ap.parse_args()
    if a.stills:
        want = sorted(float(s) for s in a.stills.split(","))
        out = Path(a.out)
        for t, picture in frames(a.cast, a.fps, a.scale):
            while want and t >= want[0]:
                name = out.with_name(f"{out.stem}-{want.pop(0):04.1f}{out.suffix}")
                Image.fromarray(picture).save(name)
                print(name)
            if not want:
                break
        return
    pipe = None
    for t, picture in frames(a.cast, a.fps, a.scale):
        if pipe is None:
            h, w = picture.shape[:2]
            cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w}x{h}", "-r", str(a.fps), "-i", "-"]
            if a.audio:
                cmd += ["-i", a.audio, "-c:a", "aac", "-b:a", "192k"]
            cmd += ["-c:v", "libx264", "-preset", "veryfast", "-crf", "16", "-pix_fmt", "yuv420p", "-movflags", "+faststart", a.out]
            pipe = subprocess.Popen(cmd, stdin=subprocess.PIPE)
        pipe.stdin.write(picture.tobytes())
    pipe.stdin.close()
    raise SystemExit(pipe.wait())


if __name__ == "__main__":
    main()
