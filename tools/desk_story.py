#!/usr/bin/env python3
"""Play a .story file on a WibWob-DOS desk: windows, a cast of text figures and a timeline of moves.

    python3 tools/desk_story.py FILE.story            lay out the stage and play the timeline in a loop
    python3 tools/desk_story.py FILE.story --once     one pass
    python3 tools/desk_story.py FILE.story --quiet    no spoken voices
    python3 tools/desk_story.py FILE.story --keep     use the windows already on the desk (same order)
    python3 tools/desk_story.py FILE.story --check    parse only; print the stage and the number of beats
    python3 tools/desk_story.py FILE.story --sock=P   use the desk at socket P instead of the front matter's

The format is in docs/desk-stories.md. The desk must be running (socket in the front matter, key sock).
"""
import json, os, re, shlex, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from desk_actors import Desk, Actor

CAST_OPTS = {"speed", "voice", "rate", "fg"}


class Story:
    def __init__(self, path):
        self.path = os.path.abspath(path)
        self.dir = os.path.dirname(self.path)
        self.meta = {"sock": "/tmp/wibwob_pan.sock", "floor": "22", "here": self.dir}
        self.windows, self.cast, self.beats = [], [], []
        section, in_meta, seen_meta = None, False, False
        for n, raw in enumerate(open(self.path, encoding="utf-8"), 1):
            line = raw.rstrip("\n")
            if line.strip() == "---" and not seen_meta:
                in_meta = True
                seen_meta = True
                continue
            if in_meta:
                if line.strip() == "---":
                    in_meta = False
                elif ":" in line and not line.lstrip().startswith("#"):
                    k, v = line.split(":", 1)
                    self.meta[k.strip()] = os.path.expanduser(self.sub(v.strip()))
                continue
            s = line.strip()
            if not s or s.startswith("#"):
                continue
            if s.startswith("=="):
                section = s.strip("= ").lower()
                continue
            s = self.sub(s)
            try:
                if section == "stage":
                    self.stage_line(s)
                else:
                    self.beats.append((n, [self.beat(p.strip()) for p in s.split(" | ")]))
            except Exception as e:
                sys.exit(f"{path}:{n}: {e}\n  {line}")

    def sub(self, s):
        return re.sub(r"\$(\w+)", lambda m: self.meta.get(m.group(1), m.group(0)), s)

    @staticmethod
    def args(tokens):
        pos, kv = [], {}
        for t in tokens:
            if "=" in t and re.match(r"^\w+=", t):
                k, v = t.split("=", 1)
                kv[k] = v
            else:
                pos.append(t)
        return pos, kv

    def stage_line(self, s):
        pos, kv = self.args(shlex.split(s))
        kind, name = pos[0], pos[1]
        if kind == "window":
            self.windows.append((name, kv))
        elif kind == "cast":
            self.cast.append((name, kv))
        else:
            raise ValueError("a stage line starts with window or cast")

    def beat(self, s):
        m = re.match(r"^(\w+):\s+(.*)$", s)
        if m:
            return ("say", m.group(1), [m.group(2)], {})
        pos, kv = self.args(shlex.split(s))
        if pos[0] in ("wait", "camera", "slide", "keys", "stop"):
            return (pos[0], None, pos[1:], kv)
        return (pos[1], pos[0], pos[2:], kv)

    def pose_text(self, v):
        for p in (os.path.join(self.dir, v), os.path.join(self.meta.get("primers", ""), v + ".txt"), v):
            if os.path.isfile(p):
                return open(p, encoding="utf-8").read().rstrip("\n")
        raise FileNotFoundError("no drawing for " + v)


class Player:
    def __init__(self, story, sound=True, keep=False):
        self.s = story
        self.desk = Desk(story.meta["sock"], sound=sound)
        self.floor = int(story.meta["floor"])
        self.win, self.who, self.orbits = {}, {}, {}
        self.build(keep)

    def build(self, keep):
        d = self.desk
        if keep:
            ids = [w["id"] for w in json.loads(d.ipc("get_state"))["windows"]]
            ids.sort(key=lambda i: int(re.sub(r"\D", "", i) or 0))
            self.win = {name: ids[i] for i, (name, _) in enumerate(self.s.windows)}
        else:
            d.ipc("close_all")
            d.ipc("sprite_clear")
            d.ipc("pan_home")
            time.sleep(1.0)
            for name, kv in self.s.windows:
                w, h = (int(v) for v in kv.get("size", "82x27").split("x"))
                x, y = (int(v) for v in kv["at"].split(","))
                ex = kv.get("exec")
                if "text" in kv:
                    sh = tempfile.NamedTemporaryFile("w", suffix=".sh", delete=False)
                    sh.write("#!/bin/sh\nprintf '\\033[2J\\033[H\\033[?25l'; cat " + shlex.quote(os.path.join(self.s.dir, kv["text"])) + "; sleep 1000000\n")
                    sh.close()
                    os.chmod(sh.name, 0o755)
                    ex = sh.name
                r = d.ipc("open_terminal", exec=ex, title=kv.get("title", name.upper()), x=2, y=1, w=w, h=h)
                wid = json.loads(r)["id"]
                d.ipc("resize_window", id=wid, width=w, height=h)
                d.ipc("move_window", id=wid, x=x, y=y)
                self.win[name] = wid
        self.home = {n: tuple(int(v) for v in kv["at"].split(",")) for n, kv in self.s.windows}
        for name, kv in self.s.cast:
            poses = {k: self.s.pose_text(v) for k, v in kv.items() if k not in CAST_OPTS}
            self.who[name] = Actor(d, name, poses, fg=int(kv.get("fg", 15)), speed=float(kv.get("speed", 14)),
                                   voice=kv.get("voice"), rate=int(kv.get("rate", 190)))

    # positions: a number, floor (feet on the floor row), floor-3, left, right (touching that edge)
    def X(self, a, v, win=None):
        if v == "left":
            return 0
        if v == "right":
            return self.desk.inside(win or a.win)[0] - a.w
        return int(v)

    def Y(self, a, v):
        m = re.match(r"^floor([+-]\d+)?$", v)
        return self.floor - a.h + int(m.group(1) or 0) if m else int(v)

    def run(self, beat):
        verb, name, p, kv = beat
        d, a = self.desk, self.who.get(name)
        if name is not None and a is None:
            raise ValueError(f"{name} is not in the cast")
        f = lambda k, default: float(kv.get(k, default))
        if verb == "say":
            hold = 0.9 + 0.06 * len(p[0])
            a.say(p[0], secs=hold + 0.5)
            time.sleep(hold)
        elif verb == "wait":
            time.sleep(float(p[0]))
        elif verb == "put":
            a.put(self.win[p[0]], self.X(a, p[1], self.win[p[0]]), self.Y(a, p[2]))
        elif verb == "float":
            a.float_at(int(p[0]), int(p[1]))
        elif verb == "hop":
            a.hop(self.X(a, p[0]), step=int(f("step", 7)), arc=int(f("arc", 2)))
        elif verb == "walk":
            a.walk(self.X(a, p[0]), self.Y(a, p[1]) if len(p) > 1 else None)
        elif verb == "cross":
            a.cross(self.win[p[0]], p[1] if len(p) > 1 else "right")
        elif verb == "jump":
            w = self.win[p[0]]
            if "rest" in kv:
                a.pose(a.rest)
                time.sleep(f("rest", 0.3))
            a.jump(w, self.X(a, p[1], w), self.Y(a, p[2]), arc=int(f("arc", 8)), ms=int(f("ms", 900)))
        elif verb == "fly":
            was = a.speed
            a.speed = f("speed", was)
            a.fly(int(p[0]), int(p[1]), arc=int(f("arc", 0)))
            a.speed = was
        elif verb == "pose":
            a.pose(p[0])
        elif verb == "orbit":
            stop = threading.Event()
            pts = [tuple(int(v) for v in q.split(",")) for q in p]
            def loop():
                a.float_at(*pts[-1])
                while not stop.is_set():
                    for q in pts:
                        if stop.is_set():
                            break
                        a.fly(*q, arc=int(f("arc", 2)))
            self.orbits[name] = stop
            threading.Thread(target=loop, daemon=True).start()
        elif verb == "stop":
            for n in p or list(self.orbits):
                if n in self.orbits:
                    self.orbits.pop(n).set()
        elif verb == "camera":
            x, y = (0, 0) if p[0] == "home" else (int(p[0]), int(p[1]))
            d.camera(x, y, ms=int(f("ms", 1500)))
        elif verb == "slide":
            w = self.win[p[0]]
            if p[1] == "home":
                now = d.window(w)
                dx, dy = self.home[p[0]][0] - now["x"], self.home[p[0]][1] - now["y"]
            else:
                dx, dy = int(p[1]), int(p[2])
            riders = [self.who[n] for n in kv.get("with", "").split(",") if n]
            d.slide(w, dx, dy, ms=int(f("ms", 1500)), riders=riders)
        elif verb == "keys":
            for _ in range(int(f("times", 1))):
                d.ipc("resident_key", id=self.win[p[0]], keys=p[1])
                time.sleep(f("every", 200) / 1000)
        else:
            raise ValueError("unknown verb " + verb)

    def play(self):
        for n, group in self.s.beats:
            try:
                if len(group) == 1:
                    self.run(group[0])
                else:
                    ts = [threading.Thread(target=self.run, args=(b,)) for b in group]
                    for t in ts:
                        t.start()
                    for t in ts:
                        t.join()
            except Exception as e:
                raise RuntimeError(f"{self.s.path}:{n}: {e}") from e

    def end(self):
        for st in self.orbits.values():
            st.set()
        self.orbits = {}
        time.sleep(0.3)
        for a in self.who.values():
            a.hush()


def main():
    files = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not files:
        sys.exit(__doc__)
    story = Story(files[0])
    for a in sys.argv[1:]:
        if a.startswith("--sock="):
            story.meta["sock"] = a.split("=", 1)[1]
    if "--check" in sys.argv:
        print(story.meta.get("title", ""), "|", len(story.windows), "windows:", " ".join(n for n, _ in story.windows),
              "| cast:", " ".join(n for n, _ in story.cast), "|", len(story.beats), "beats")
        return
    pl = Player(story, sound="--quiet" not in sys.argv, keep="--keep" in sys.argv)
    time.sleep(2.0)
    try:
        while True:
            try:
                pl.play()
            except RuntimeError as e:       # a window was closed or the desk restarted: lay the stage out again
                if "--once" in sys.argv:
                    raise
                print(e, "- laying the stage out again", file=sys.stderr, flush=True)
                time.sleep(3.0)
                pl.orbits = {}
                pl.build(False)
                time.sleep(2.0)
                continue
            pl.end()
            if "--once" in sys.argv:
                break
    except KeyboardInterrupt:
        pl.end()


if __name__ == "__main__":
    main()
