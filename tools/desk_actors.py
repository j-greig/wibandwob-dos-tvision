#!/usr/bin/env python3
"""Move text figures between windows on a WibWob-DOS desk (docs/desk-sprites.md).

    from desk_actors import Desk, Actor
    desk = Desk("/tmp/wibwob_pan.sock")
    cat = Actor(desk, "scramble", {"sit": SIT_TEXT, "walk": WALK_TEXT})
    cat.put(win_a, 10, 18)                 # cells inside window A's frame
    cat.walk(60)                           # along the row, inside the window
    cat.cross(win_b, "right")              # off A's right edge, in at B's left edge, as if the edges touch
    cat.jump(win_c, 30, 18, arc=8)         # through the air over the desk, visible between the windows
    cat.hop(40)                            # along the row in small hops
    bird.float_at(100, 40); bird.fly(10, 20)   # unbound: world cells, over the desk and the windows
    cat.say("no.")                         # a line above the head; spoken when the Actor has voice=

Positions are cells inside a window's frame (0,0 is the first cell inside it). Each call returns when
the move has ended. Text is in the primer-file form: optional first line FPS=n, frames split by ----.
"""
import random, json, re, socket, subprocess, threading, time, urllib.parse


class Desk:
    def __init__(self, sock="/tmp/wibwob_pan.sock", sound=True):
        """sound=False keeps Actor.say to text only."""
        self.sock, self.sound = sock, sound

    def ipc(self, cmd, **kv):
        parts = ["cmd:" + cmd] + [f"{k}={urllib.parse.quote(str(v), safe='')}" for k, v in kv.items()]
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(5)
        s.connect(self.sock)
        s.sendall((" ".join(parts) + "\n").encode())
        out = b""
        try:
            while True:
                b = s.recv(65536)
                if not b:
                    break
                out += b
        except socket.timeout:
            pass
        s.close()
        return out.decode("utf-8", "replace").strip()

    def window(self, wid):
        """World position and size of a window: {x, y, w, h} (x,y the frame's top-left cell)."""
        for w in json.loads(self.ipc("get_state"))["windows"]:
            if w["id"] == wid:
                return {"x": w["world_x"], "y": w["world_y"], "w": w["w"], "h": w["h"]}
        raise KeyError(wid)

    def inside(self, wid):
        """Cells inside the frame: (width, height)."""
        w = self.window(wid)
        return w["w"] - 2, w["h"] - 2

    def camera(self, x, y, ms=1500):
        """Pan the view so world cell x,y is its top-left cell, eased over ms."""
        st = json.loads(self.ipc("pan_state"))
        x0, y0 = st["x"], st["y"]
        last, t0 = (x0, y0), time.time()
        while True:
            t = min(1.0, (time.time() - t0) * 1000 / max(1, ms))
            e = t * t * (3 - 2 * t)
            p = (round(x0 + (x - x0) * e), round(y0 + (y - y0) * e))
            if p != last:
                self.ipc("pan_to", x=p[0], y=p[1])
                last = p
            if t >= 1.0:
                break
            time.sleep(0.015)

    def slide(self, wid, dx, dy, ms=1500, riders=()):
        """Move a window by dx,dy cells over ms. Figures bound to it move with it; riders (unbound
        Actors) are moved by the same amount in the same steps, as if the window pushed them."""
        w = self.window(wid)
        start = [(a, a.x, a.y) for a in riders]
        last, t0 = (0, 0), time.time()
        while True:
            t = min(1.0, (time.time() - t0) * 1000 / max(1, ms))
            p = (round(dx * t), round(dy * t))
            if p != last:
                st = json.loads(self.ipc("pan_state"))      # the view may be panning at the same time
                self.ipc("move_window", id=wid, x=w["x"] - st["x"] + p[0], y=w["y"] - st["y"] + p[1])
                for a, ax, ay in start:
                    a.x, a.y = ax + p[0], ay + p[1]
                    a._set(x=a.x, y=a.y)
                last = p
            if t >= 1.0:
                break
            time.sleep(0.015)


def size(text):
    rows = [l for l in text.split("\n") if not l.startswith("FPS=")]
    if "----" in rows:
        rows = rows[: rows.index("----")]
    return max(len(r) for r in rows), len(rows)


class Actor:
    def __init__(self, desk, name, poses, fg="auto", speed=14.0, voice=None, rate=190, face=None):
        """poses: {name: text}; the first is the resting pose, "walk" (if present) is shown while moving.
        speed is cells per second. voice is a macOS say voice for Actor.say (None: text only).
        face: {"mouth": (row, col), "eyes": [(row, col), ...], "pool": "mouth glyphs", "bar": "wib"|"wob"|None} for the
        resting pose. With a face the eyes blink every few seconds, the mouth moves while say() speaks, and when bar
        is set the menu-bar kaomoji moves the same mouth at the same moment."""
        self.face, self.talking, self.cur = face, False, None
        if face:
            threading.Thread(target=self._blink, daemon=True).start()
        self.desk, self.name, self.poses, self.fg, self.speed = desk, name, poses, fg, speed
        self.voice, self.rate, self.line = voice, rate, None
        self.rest = next(iter(poses))
        self.w, self.h = size(poses[self.rest])
        self.win, self.x, self.y = None, 0, 0

    def _set(self, name=None, **kv):
        r = self.desk.ipc("sprite", name=name or self.name, **kv)
        if r.startswith("err"):
            raise RuntimeError(r)

    def _faced(self, mouth=None, shut=False):
        """The resting pose with another mouth glyph, or with the eyes shut."""
        rows = [list(r) for r in self.poses[self.rest].split("\n")]
        if mouth:
            r, c = self.face["mouth"]
            rows[r][c] = mouth
        if shut:
            for r, c in self.face["eyes"]:
                rows[r][c] = "─"
        return "\n".join("".join(r) for r in rows)

    def _bar(self, mouth="‿", shut=False):
        who = self.face.get("bar")
        if who:
            e = "―――" if shut else ("◕◕⚆" if who == "wib" else "⚆◕◕")
            m0, m1 = (mouth, "‿") if who == "wib" else ("‿", mouth)
            self.desk.ipc("chrome_set", part="kaomoji", text=f"༼つ{e[0]}{m0}{e[1]}{m1}{e[2]}༽つ")

    def _blink(self):
        while True:
            time.sleep(random.uniform(2.5, 6.0))
            if self.talking or self.cur not in (None, self.rest):
                continue
            try:
                self._set(text=self._faced(shut=True))
                time.sleep(0.16)
                if not self.talking:
                    self._set(text=self.poses[self.rest])
            except (OSError, RuntimeError):
                return

    def _talk(self, proc, secs):
        """Move the mouth until the voice stops (or for secs when there is no voice); one blink in a long line."""
        self.talking, end, n = True, time.time() + (30 if proc else secs), 0
        try:
            while time.time() < end and (proc is None or proc.poll() is None):
                n += 1
                shut = n % 23 == 0
                m = random.choice(self.face["pool"])
                if self.cur in (None, self.rest):
                    self._set(text=self._faced(m, shut))
                self._bar(m, shut)
                time.sleep(0.12)
            if self.cur in (None, self.rest):
                self._set(text=self.poses[self.rest])
            if self.face.get("bar"):
                self.desk.ipc("chrome_set", part="kaomoji", text="༼つ◕‿◕‿◕༽つ")
        except (OSError, RuntimeError):
            pass
        self.talking = False

    def _line_at(self):
        return self.x + (self.w - len(self.line)) // 2, max(0, self.y - 2)

    turn = threading.Lock()      # one voice at a time across every actor on the desk

    def say(self, text, secs=2.4):
        """Show one line of text above the figure for secs seconds and speak it with the actor's voice.
        Returns at once. With sound on, a line waits until the actor speaking before it has finished, so two
        voices never overlap; the text appears when the voice starts. The line follows walk and hop; cross, jump
        and fly remove it."""
        if self.voice and self.desk.sound:
            threading.Thread(target=self._say_turn, args=(text, secs), daemon=True).start()
        else:
            self._say_now(text, secs, None)

    def _say_turn(self, text, secs):
        with Actor.turn:
            spoken = re.sub(r"[^\w\s.,?!']", " ", text).strip()
            proc = subprocess.Popen(["say", "-v", self.voice, "-r", str(self.rate), spoken])
            try:
                self._say_now(text, secs, proc)
            except (OSError, RuntimeError):
                pass
            proc.wait()
            time.sleep(0.25)

    def _say_now(self, text, secs, proc):
        self.line = text
        bx, by = self._line_at()
        shown = "\u00a0" + text.replace(" ", "\u00a0") + "\u00a0"   # a plain space in a sprite is see-through
        bx -= 1
        self._set(name=self.name + "!", text=shown, win=self.win or "", x=bx, y=by, fg=self.fg,
                  air=0 if self.win else 1, front=1)
        if self.face and not self.talking:
            threading.Thread(target=self._talk, args=(proc, max(1.0, len(text) / 14)), daemon=True).start()
        threading.Timer(secs, lambda: self.hush(text)).start()

    def hush(self, only=None):
        if self.line is not None and (only is None or only == self.line):
            self.line = None
            self.desk.ipc("sprite_clear", name=self.name + "!")

    def _line_to(self, ms, arc=0):
        if self.line is not None:
            bx, by = self._line_at()
            self._set(name=self.name + "!", to_x=bx, to_y=by, ms=ms, arc=arc)

    def pose(self, pose):
        self.cur = pose
        self._set(text=self.poses[pose])

    def put(self, win, x, y, pose=None):
        self.win, self.x, self.y = win, x, y
        self._set(text=self.poses[pose or self.rest], win=win, x=x, y=y, fg=self.fg, air=0)

    def _ms(self, cells):
        return max(1, int(abs(cells) / self.speed * 1000))

    def walk(self, x, y=None, wait=True):
        """Move inside the current window to x (and y)."""
        y = self.y if y is None else y
        ms = self._ms(max(abs(x - self.x), abs(y - self.y) * 2))
        if "walk" in self.poses:
            self.pose("walk")
        self._set(to_x=x, to_y=y, ms=ms)
        self.x, self.y = x, y
        self._line_to(ms)
        if wait:
            time.sleep(ms / 1000)
            self.pose(self.rest)
        return ms

    def world(self):
        """The figure's top-left cell in world cells."""
        if self.win is None:
            return self.x, self.y
        a = self.desk.window(self.win)
        return a["x"] + 1 + self.x, a["y"] + 1 + self.y

    def hop(self, x, step=7, arc=2):
        """Move along the row to x in hops of step cells, each arc cells high."""
        while self.x != x:
            nx = x if abs(x - self.x) <= step else self.x + (step if x > self.x else -step)
            ms = max(180, self._ms(abs(nx - self.x)))
            self._set(to_x=nx, to_y=self.y, ms=ms, arc=arc)
            self.x = nx
            self._line_to(ms, arc)
            time.sleep(ms / 1000 + 0.06)

    def float_at(self, wx, wy, pose=None, air=1):
        """Unbind: put the figure at world cell wx,wy. air=1 shows it over the desk and every window."""
        self.win, self.x, self.y = None, wx, wy
        self._set(text=self.poses[pose or self.rest], win="", x=wx, y=wy, fg=self.fg, air=air)

    def fly(self, wx, wy, arc=0, pose=None):
        """An unbound figure moves to world cell wx,wy at its speed. Poses "right" and "left", if
        present, are picked from the direction of travel."""
        self.hush()
        if self.win is not None:            # leave the window first
            sx, sy = self.world()
            self.win, self.x, self.y = None, sx, sy
            self._set(win="", x=sx, y=sy, air=1, front=1)
        if pose is None:
            pose = "right" if wx > self.x and "right" in self.poses else "left" if wx < self.x and "left" in self.poses else None
        if pose:
            self.pose(pose)
        ms = self._ms(max(abs(wx - self.x), abs(wy - self.y) * 2))
        self._set(to_x=wx, to_y=wy, ms=ms, arc=arc)
        self.x, self.y = wx, wy
        time.sleep(ms / 1000)

    def cross(self, to_win, side="right", y=None):
        """Leave the current window through one edge and enter to_win through the opposite edge, with
        no gap: the part that has left one window is already showing in the other. Ends fully inside
        to_win, touching the edge it came in by. y= sets the row in to_win (default: the same row)."""
        self.hush()
        aw, ah = self.desk.inside(self.win)
        bw, bh = self.desk.inside(to_win)
        y2 = self.y if y is None else y
        # (start in B, end in A, end in B) for the twin and the leaver
        if side == "right":
            ax, ay, bx0, by0, bx1, by1 = aw, self.y, self.x - aw, y2, 0, y2
        elif side == "left":
            ax, ay, bx0, by0, bx1, by1 = -self.w, self.y, bw + self.x, y2, bw - self.w, y2
        elif side == "down":
            ax, ay, bx0, by0, bx1, by1 = self.x, ah, self.x, self.y - ah, self.x, 0
        else:  # up
            ax, ay, bx0, by0, bx1, by1 = self.x, -self.h, self.x, bh + self.y, self.x, bh - self.h
        cells = max(abs(ax - self.x), abs(ay - self.y) * 2)
        ms = self._ms(cells)
        text = self.poses["walk" if "walk" in self.poses else self.rest]
        twin = self.name + "~"
        self._set(text=text)
        self._set(name=twin, text=text, win=to_win, x=bx0, y=by0, fg=self.fg)
        self._set(to_x=ax, to_y=ay, ms=ms)
        self._set(name=twin, to_x=bx1, to_y=by1, ms=ms)
        time.sleep(ms / 1000)
        self.put(to_win, bx1, by1)
        self.desk.ipc("sprite_clear", name=twin)

    def jump(self, to_win, x, y, arc=8, ms=900, pose=None, air=1):
        """Leave the window and fly to cell x,y of to_win in an arc arc cells high, visible over the desk.
        The figure shows over the desk, the window frames and every window on the way."""
        self.hush()
        b = self.desk.window(to_win)
        wx0, wy0 = self.world()
        wx1, wy1 = b["x"] + 1 + x, b["y"] + 1 + y
        if pose or "jump" in self.poses:
            self.pose(pose or "jump")
        self._set(win="", x=wx0, y=wy0, air=air, front=1)
        self._set(to_x=wx1, to_y=wy1, ms=ms, arc=arc)
        time.sleep(ms / 1000)
        self.put(to_win, x, y)
