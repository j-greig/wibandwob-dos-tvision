"""The sandbox: every submitted disk is played once here before anyone else sees it, and the review queue.

    queued   -> played (or failed)   by play_queue(): checks, cleans and records each disk
    played   -> accepted / rejected  by review(): Wib and Wob (the wake) or James

What the sandbox does per kind:
    film    re-encodes the cast through the door's own screen, so only cursor moves, colours and text survive;
            caps it at 5 minutes and 200x60 cells
    story   plays STORY.STY on a private desk (its own tmux server and socket) and records the screen as a cast
    game    checks the room graph
    primer  strips control characters
Every disk's words are also scanned for lines that read like instructions to a model or carry links; those are
flagged for the reviewer, never removed or obeyed.
"""
from __future__ import annotations

import gzip
import json
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

from . import disk as D
from .vt import Screen, clean, read_cast

FLAG_RE = re.compile(r"(ignore (all|any|previous|prior)|system prompt|you are (now|an?)\b|disregard|"
                     r"api[_ -]?key|password|https?://|<\s*/?\s*(system|assistant|tool)|\bsudo\b|curl\s)", re.I)
MAX_S, MAX_W, MAX_H = 300.0, 200, 60
REPO = Path(__file__).resolve().parents[3]


def flags_in(text: str) -> list[str]:
    out = []
    for line in text.splitlines():
        m = FLAG_RE.search(line)
        if m:
            out.append(line.strip()[:120])
    return out[:10]


STORY_META = {"title", "about", "sock", "floor"}
STORY_BEATS = {"wait", "camera", "slide"}          # plus "<actor> <move>" lines and "<actor>: words"
STORY_FILE = re.compile(r"^[a-z0-9_-]{1,8}\.txt$")


def check_story(text: str, files) -> list[str]:
    """A guest story may only lay out text windows and move its own cast. It may not run a command (exec=),
    press keys, read a file outside its disk, or name primer folders. Returns the problems, empty when fine."""
    names = {n.lower() for n in files}
    bad, section, in_meta, seen_meta = [], "", False, False
    for n, raw in enumerate(text.splitlines(), 1):
        s = raw.strip()
        if s == "---" and not seen_meta:
            in_meta, seen_meta = not in_meta, seen_meta or in_meta
            continue
        if in_meta:
            if ":" in s and not s.startswith("#") and s.split(":", 1)[0].strip() not in STORY_META:
                bad.append(f"line {n}: front matter key {s.split(':', 1)[0].strip()!r} is not allowed")
            continue
        if not s or s.startswith("#"):
            continue
        if s.startswith("=="):
            section = s.strip("= ").lower()
            continue
        if "exec=" in s or "$" in s or "~" in s:
            bad.append(f"line {n}: no commands, variables or home paths in a guest story")
        words = s.split()
        if section == "timeline" and words[0] in ("keys", "stop"):
            bad.append(f"line {n}: a guest story cannot press keys or stop the desk")
        for tok in words:
            if "=" in tok and not tok.endswith(":"):
                k, v = tok.split("=", 1)
                if k in ("text", "rest") or (section == "stage" and words[0] == "cast" and k not in
                                             ("speed", "voice", "rate", "fg")):
                    if not (STORY_FILE.match(v) and v in names):
                        bad.append(f"line {n}: {k}={v} must name a .TXT file on this disk")
    return bad[:10]


def write_cast(path: Path, width: int, height: int, frames: list[tuple[float, list[str]]], title: str = ""):
    """frames of plain text lines -> asciicast v2 (gz when path ends .GZ), each frame redrawn in full."""
    opener = gzip.open if str(path).lower().endswith(".gz") else open
    with opener(path, "wt", encoding="utf-8") as f:
        f.write(json.dumps({"version": 2, "width": width, "height": height, "title": title}) + "\n")
        for t, lines in frames:
            buf = "\x1b[2J" + "".join(f"\x1b[{i + 1};1H{line}" for i, line in enumerate(lines[:height]))
            f.write(json.dumps([round(t, 3), "o", buf], ensure_ascii=False) + "\n")


def reencode_cast(src: Path, dst: Path) -> dict:
    header, events = read_cast(src)
    w = max(10, min(MAX_W, int(header.get("width", 80))))
    h = max(5, min(MAX_H, int(header.get("height", 25))))
    out = gzip.open(dst, "wt", encoding="utf-8")
    n, last = 0, 0.0
    with out:
        out.write(json.dumps({"version": 2, "width": w, "height": h, "title": "guest disk"}) + "\n")
        for t, data in events:
            if t > MAX_S:
                break
            out.write(json.dumps([round(max(last, t), 3), "o", clean(data)], ensure_ascii=False) + "\n")
            last, n = max(last, t), n + 1
    return {"width": w, "height": h, "events": n, "seconds": round(last, 1)}


def record_story(disk_dir: Path, out: Path, binary: str, name: str = "doorsandbox", cols: int = 100, rows: int = 30,
                 every: float = 0.5, limit_s: float = 120.0) -> dict:
    """Play a story disk on a private desk and record its screen. Returns what was recorded."""
    import sys
    sys.path.insert(0, str(REPO / "tests" / "resident"))
    from resident_lib import Desk  # the same private-desk helper the resident tests use
    from .ipc import LiveDesk

    work = Path(f"/tmp/{name}.story")
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    for p in disk_dir.iterdir():
        shutil.copy(p, work / p.name)
        if p.suffix.upper() in (".TXT", ".STY"):
            shutil.copy(p, work / p.name.lower())     # a story names its files in lower case
    desk = Desk(name, binary=binary, cols=cols, rows=rows).start()
    frames = []
    try:
        live = LiveDesk(desk.sock)
        player = subprocess.Popen([sys.executable, str(REPO / "tools" / "desk_story.py"), str(work / "story.sty"),
                                   "--once", "--quiet", f"--sock={desk.sock}"],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        t0 = time.time()
        while True:
            t = time.time() - t0
            frames.append((t, live.screen()))
            if player.poll() is not None or t > limit_s:
                break
            time.sleep(every)
        frames.append((time.time() - t0, live.screen()))
        if player.poll() is None:
            player.kill()
        err = (player.stderr.read() or "")[-400:] if player.stderr else ""
        if player.stderr:
            player.stderr.close()
    finally:
        desk.stop()
    write_cast(out, cols, rows, frames, title="story")
    return {"frames": len(frames), "seconds": round(frames[-1][0], 1), "player_rc": player.returncode,
            "player_err": err.strip()}


class Queue:
    def __init__(self, home: Path):
        self.home = Path(home)
        self.incoming = self.home / "incoming"
        self.shelf = self.home / "shelf"
        self.incoming.mkdir(parents=True, exist_ok=True)

    def state_of(self, qid: str) -> dict:
        p = self.incoming / qid / "STATE.JSON.txt"
        return json.loads(p.read_text()) if p.exists() else {"state": "queued"}

    def _set(self, qid: str, **kw):
        st = {**self.state_of(qid), **kw, "at": time.time()}
        # kept beside the disk but outside its file list (ends .txt so the disk loader skips it as metadata)
        (self.incoming / qid / "STATE.JSON.txt").write_text(json.dumps(st))
        with open(self.home / "incoming.jsonl", "a", encoding="utf-8") as f:
            f.write(json.dumps({"at": time.time(), "queue": qid, **kw}) + "\n")
        return st

    def items(self) -> list[tuple[str, dict]]:
        return [(p.name, self.state_of(p.name)) for p in sorted(self.incoming.iterdir()) if p.is_dir()]

    def play(self, qid: str, desk_binary: str = "") -> dict:
        src = self.incoming / qid / "disk"
        if not src.exists():
            src = self.incoming / qid
        stage = Path(f"/tmp/door-play-{qid}")
        shutil.rmtree(stage, ignore_errors=True)
        stage.mkdir(parents=True)
        for p in src.iterdir():
            if p.is_file() and D.NAME_RE.match(p.name):
                shutil.copy(p, stage / p.name)
        try:
            d = D.load(stage, origin="guest")
            words = "\n".join((stage / n).read_text(encoding="utf-8", errors="replace")
                              for n in d.files if n.endswith((".TXT", ".JSON", ".STY")))
            info = {}
            if d.kind == "film":
                cp = d.cast_path()
                tmp = stage / "FILM.NEW"
                info = reencode_cast(cp, tmp)
                cp.unlink()
                tmp.rename(stage / "FILM.CAST.GZ")
            elif d.kind == "story":
                problems = check_story((stage / "STORY.STY").read_text(encoding="utf-8", errors="replace"), d.files)
                if problems:
                    return self._set(qid, state="failed", why="; ".join(problems)[:300])
                binary = desk_binary or os.environ.get("WWDOS_BIN", "")
                if not binary or not Path(binary).exists():
                    return self._set(qid, state="waiting", why="a story disk needs a desk binary (WWDOS_BIN) to play")
                info = record_story(stage, stage / "FILM.CAST.GZ", binary)
            elif d.kind == "primer":
                p = stage / "PRIMER.TXT"
                p.write_text(D.SAFE_TEXT.sub("", p.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
            if d.cast_path() is not None or (stage / "FILM.CAST.GZ").exists():
                _, events = read_cast(stage / "FILM.CAST.GZ")
                words += "\n" + re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "\n", "".join(data for _, data in events))
            flags = flags_in(words)
            D.load(stage, origin="guest")                       # still a good disk after cleaning
            played = self.incoming / qid / "played"
            shutil.rmtree(played, ignore_errors=True)
            shutil.copytree(stage, played)
            return self._set(qid, state="played", title=d.title, kind=d.kind, flags=flags, info=info)
        except (D.DiskError, OSError, ValueError, json.JSONDecodeError, RuntimeError) as e:
            return self._set(qid, state="failed", why=str(e)[:300])
        finally:
            shutil.rmtree(stage, ignore_errors=True)

    def play_all(self, desk_binary: str = "") -> list[dict]:
        return [{"queue": q, **self.play(q, desk_binary)} for q, st in self.items()
                if st.get("state") in ("queued", "waiting")]

    def review(self, qid: str, accept: bool, by: str, why: str = "") -> dict:
        st = self.state_of(qid)
        if st.get("state") != "played":
            raise ValueError(f"{qid} is {st.get('state')}; only a played disk can be reviewed")
        if accept:
            src = self.incoming / qid / "played"
            d = D.load(src, origin="guest")
            name = re.sub(r"[^A-Z0-9]", "", d.title.upper())[:8] or qid.upper()
            dest = self.shelf / name
            n = 1
            while dest.exists():
                dest = self.shelf / f"{name[:6]}{n:02d}"
                n += 1
            self.shelf.mkdir(exist_ok=True)
            shutil.copytree(src, dest)
            return self._set(qid, state="accepted", by=by, why=why, shelf=dest.name.lower())
        return self._set(qid, state="rejected", by=by, why=why)
