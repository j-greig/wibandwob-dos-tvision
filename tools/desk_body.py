#!/usr/bin/env python3
"""Play a Claude Code session on a WibWob-DOS pan desk as errands run by beings between windows.

    python3 tools/desk_body.py --sock=/tmp/wibwob_pan.sock --transcript ~/.claude/projects/<project-dir>/
    python3 tools/desk_body.py --sock=PATH --replay FILE.jsonl --from 1050 --speed 4

The transcript is the session's JSONL file (a directory means: follow its newest *.jsonl). Every movement
comes from one transcript record:

    Read, Grep, Glob, WebFetch, Skill, a reading or running Bash command   Wob goes to the place, brings a tag back
    Edit, Write, a Bash command that writes files (cp mv rm mkdir >)       Wib takes a tag from CARRIED to the place
    grep / rg / find / Grep / Glob                                         Wob walks along every open place first
    a tool_result with is_error                                            the tag turns to "x word", Scramble wakes
    Agent                                                                  a small figure leaves the desk, returns with a tag
    a message from James                                                   a tag from the JAMES window to CARRIED
    end of a turn (system turn_duration)                                   Wib and Wob stand at the JAMES window
    compaction (isCompactSummary)                                          CARRIED empties to a two-line pile, places close
    no record for a while                                                  Scramble sleeps

Places are windows opened when the session first touches them, named from the path (a repo under ~/Repos,
the thinking store, memory, skills, scratch, the web). Only file names and the first word of commands are
shown, never command output or message text beyond three words. Standard library only. No sound.
"""
import argparse, glob, json, os, queue, re, shlex, socket, tempfile, threading, time, urllib.parse

HOME = os.path.expanduser("~")
VIEW_W, VIEW_H = 160, 48
SLOTS = [(2 + 31 * i, 1) for i in range(5)]          # place windows, frame top-left, world cells
SLOT_W, SLOT_H = 30, 11
CARRIED = (44, 24, 72, 23)                           # x, y, w, h
JAMES = (2, 33, 30, 9)
HOME_WOB, HOME_WIB = (31, 29), (118, 29)
CAT_AT = (144, 41)
SEARCH = {"grep", "rg", "egrep", "find", "fd", "mdfind", "ag", "Grep", "Glob"}
WRITE_CMDS = {"cp", "mv", "rm", "mkdir", "touch", "ln", "tee", "patch", "sed"}
SKIP_TOOLS = {"REPL", "Poll", "describeTool", "searchTools", "ToolSearch", "TaskOutput"}


class Desk:
    def __init__(self, sock):
        self.sock, self.lock = sock, threading.Lock()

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

    def sprite(self, name, **kv):
        return self.ipc("sprite", name=name, **kv)


def drawing(primers, name):
    return open(os.path.join(primers, name + ".txt"), encoding="utf-8").read().rstrip("\n")


def tagtext(s):
    return " " + s.replace(" ", " ") + " "       # a plain space in a sprite is see-through


# ------------------------------------------------------------------ reading the transcript

def place_of(path, cwd):
    p = os.path.expanduser(path)
    if p.startswith(("http://", "https://")):
        return "the web"
    if not p.startswith("/"):
        p = os.path.join(cwd or HOME, p)
    if "/wibwob-brain/" in p:
        return "thinking store"
    if "/memories/" in p or re.search(r"/\.claude/projects/[^/]+/memory/", p):
        return "memory"
    if "/.claude/skills/" in p or "/.claude/plugins/" in p:
        return "skills"
    if p.startswith(("/tmp", "/private/tmp", "/var/folders")):
        return "scratch"
    m = re.match(re.escape(HOME) + r"/Repos/([^/]+)", p)
    if m:
        return m.group(1)
    if p.startswith(HOME + "/.claude"):
        return "claude config"
    return "elsewhere"


PATHISH = re.compile(r"(?:^|(?<=[\s'\"=(]))(https?://[^\s'\"]+|~?/[A-Za-z0-9_.@~+-][^\s'\"<>|;&)]*)")


def read_command(cmd, cwd):
    """(place, word, writes, file) for a shell command line."""
    s = cmd.strip()
    m = re.match(r"cd\s+('[^']+'|\"[^\"]+\"|\S+)\s*(?:&&|;)\s*(.*)", s, re.S)
    if m:
        cwd = m.group(1).strip("'\"")
        s = m.group(2)
    try:
        words = shlex.split(s.split("\n")[0], posix=True)
    except ValueError:
        words = s.split()
    while words and ("=" in words[0] and not words[0].startswith("/")):
        words = words[1:]                                       # VAR=value prefixes
    words = [w.strip(";|&()") for w in words]
    word = os.path.basename(words[0]) if words and words[0] else "sh"
    if word in ("uv", "uvx") and len(words) > 2 and words[1] == "run":
        word = os.path.basename(words[2])
    elif word in ("python3", "python", "perl", "bash", "sh", "node") and len(words) > 1 and not words[1].startswith("-"):
        word = os.path.basename(words[1])
    paths = [p for p in PATHISH.findall(s) if len(p) > 2 and not p.startswith("/dev/")]
    place = place_of(paths[0], cwd) if paths else place_of(cwd or HOME, cwd)
    f = os.path.basename(paths[0].rstrip("/")) if paths else ""
    if not f:
        named = [w for w in words[1:] if re.fullmatch(r"[\w./~-]+\.[A-Za-z0-9]{1,5}", w) and not w.startswith("-")]
        f = os.path.basename(named[-1]) if named else ""
    writes = (word in WRITE_CMDS and not (word == "sed" and " -i" not in s)) or bool(re.search(r"[^2&]>\s*[~/\w]", s) and "/dev/null" not in s.split(">")[-1][:12])
    return place, word[:18], writes, f[:22]


def events(rec, st):
    """Turn one transcript record into zero or more events (dicts)."""
    t = rec.get("type")
    cwd = rec.get("cwd") or st.get("cwd")
    st["cwd"] = cwd
    out = []
    if t == "system" and rec.get("subtype") == "turn_duration":
        return [{"k": "turn_end"}]
    if t == "user" and rec.get("isCompactSummary"):
        c = rec["message"]["content"]
        txt = c if isinstance(c, str) else " ".join(b.get("text", "") for b in c if isinstance(b, dict))
        return [{"k": "compact", "words": len(txt.split())}]
    msg = rec.get("message") or {}
    c = msg.get("content")
    if t == "user" and not rec.get("isMeta") and not rec.get("isSidechain"):
        texts = [c] if isinstance(c, str) else [b.get("text", "") for b in (c or []) if isinstance(b, dict) and b.get("type") == "text"]
        for tx in texts:
            tx = tx.strip()
            if tx and not tx.startswith(("<", "[Request interrupted", "Base directory for this skill", "Caveat:")):
                w = tx.split()
                out.append({"k": "james", "words": " ".join(w[:3]) + (" .." if len(w) > 3 else "")})
    if isinstance(c, list):
        for b in c:
            if not isinstance(b, dict):
                continue
            if b.get("type") == "tool_result":
                out.append({"k": "result", "id": b.get("tool_use_id"), "err": bool(b.get("is_error"))})
            elif b.get("type") == "tool_use" and t == "assistant":
                e = tool_event(b, cwd)
                if e:
                    out.append(e)
    return out


def tool_event(b, cwd):
    name, inp, tid = b.get("name", ""), b.get("input") or {}, b.get("id")
    if name in SKIP_TOOLS or name.startswith("mcp__") and "fetch" not in name.lower():
        return None
    if name in ("Read", "NotebookRead"):
        p = inp.get("file_path", "")
        return {"k": "read", "id": tid, "place": place_of(p, cwd), "file": os.path.basename(p)[:22], "word": "read"}
    if name in ("Edit", "Write", "NotebookEdit", "MultiEdit"):
        p = inp.get("file_path") or inp.get("notebook_path", "")
        return {"k": "write", "id": tid, "place": place_of(p, cwd), "file": os.path.basename(p)[:22], "word": name.lower()}
    if name in ("Grep", "Glob"):
        p = inp.get("path") or cwd or HOME
        return {"k": "search", "id": tid, "place": place_of(p, cwd), "file": "", "word": name.lower()}
    if name in ("WebFetch", "WebSearch") or "fetch" in name.lower():
        u = inp.get("url", "")
        host = urllib.parse.urlparse(u).netloc if u else "search"
        return {"k": "read", "id": tid, "place": "the web", "file": host[:22], "word": "fetch"}
    if name == "Skill":
        return {"k": "read", "id": tid, "place": "skills", "file": str(inp.get("skill", ""))[:22], "word": "skill"}
    if name in ("Agent", "Task"):
        d = " ".join(str(inp.get("description", "agent")).split()[:3])
        return {"k": "agent", "id": tid, "word": d[:24]}
    if name == "Bash":
        place, word, writes, f = read_command(inp.get("command", ""), cwd)
        k = "search" if word in SEARCH else "write" if writes else "read"
        return {"k": k, "id": tid, "place": place, "file": f if k != "search" else "", "word": word}
    return None


# ------------------------------------------------------------------ the desk

class Body:
    def __init__(self, desk, primers, speed=1.0):
        self.d, self.speed = desk, speed
        self.move_speed = min(speed, 1.5)                   # a fast replay compresses waits more than walks
        self.tmp = tempfile.mkdtemp(prefix="desk_body_")
        self.results, self.res_cv = {}, threading.Condition()
        self.places = {}          # name -> {"win", "slot", "lines", "used"}
        self.carried = []         # lines in CARRIED since the last compaction
        self.count = 0
        self.last_event = time.time()
        self.cat_mode = None
        self.frozen = threading.Event()
        self.lock = threading.RLock()
        self.wob = {"name": "wob", "art": drawing(primers, "archangel-wob"), "home": HOME_WOB, "q": queue.Queue()}
        self.wib = {"name": "wib", "art": drawing(primers, "archangel-wib"), "home": HOME_WIB, "q": queue.Queue()}
        self.cat = {"sit": drawing(primers, "hyperpop-cat-sit"), "zz": drawing(primers, "scramble-zz"),
                    "wow": drawing(primers, "hyperpop-cat-wow")}
        self.wow_until = 0
        self.agents = {}

    # ---- windows
    def text_window(self, title, x, y, w, h, path):
        open(path, "w").write("")
        sh = os.path.join(self.tmp, os.path.basename(path) + ".sh")
        open(sh, "w").write("#!/bin/sh\nprintf '\\033[?25l'; last=\nwhile :; do c=$(cksum < %s); if [ \"$c\" != \"$last\" ]; then "
                            "printf '\\033[H\\033[2J'; cat %s; last=$c; fi; sleep 0.15; done\n" % (shlex.quote(path), shlex.quote(path)))
        os.chmod(sh, 0o755)
        r = self.d.ipc("open_terminal", exec=sh, title=title, x=x, y=y, w=w, h=h)
        wid = json.loads(r)["id"]
        self.d.ipc("resize_window", id=wid, width=w, height=h)
        self.d.ipc("move_window", id=wid, x=x, y=y)
        return wid

    def write_lines(self, path, lines, width, height):
        body = "\n".join(" " + l[: width - 3] for l in lines[-(height - 2):])
        open(path, "w").write(body)

    def setup(self):
        d = self.d
        d.ipc("close_all")
        d.ipc("sprite_clear")
        d.ipc("pan_home")
        time.sleep(0.8)
        x, y, w, h = CARRIED
        self.carried_path = os.path.join(self.tmp, "carried.txt")
        self.carried_win = self.text_window("CARRIED", x, y, w, h, self.carried_path)
        x, y, w, h = JAMES
        self.james_path = os.path.join(self.tmp, "james.txt")
        self.james_lines = []
        self.james_win = self.text_window("JAMES", x, y, w, h, self.james_path)
        for a in (self.wob, self.wib):
            d.sprite(a["name"], text=a["art"], win="", x=a["home"][0], y=a["home"][1], fg="auto", air=1)
            a["pos"] = a["home"]
        d.sprite("cat", text=self.cat["sit"], win="", x=CAT_AT[0], y=CAT_AT[1], fg="auto", air=1)
        self.cat_mode = "sit"

    def place(self, name):
        with self.lock:
            p = self.places.get(name)
            if p:
                p["used"] = time.time()
                return p
            used = {q["slot"] for q in self.places.values()}
            free = [i for i in range(len(SLOTS)) if i not in used]
            if not free:                                        # close the least recently used place
                old = min(self.places, key=lambda n: self.places[n]["used"])
                self.d.ipc("close_window", id=self.places[old]["win"])
                free = [self.places.pop(old)["slot"]]
            i = free[0]
            path = os.path.join(self.tmp, "place%d.txt" % i)
            x, y = SLOTS[i]
            wid = self.text_window(name, x, y, SLOT_W, SLOT_H, path)
            p = {"win": wid, "slot": i, "lines": [], "used": time.time(), "path": path}
            self.places[name] = p
            return p

    def place_line(self, p, line):
        p["lines"].append(line)
        self.write_lines(p["path"], p["lines"], SLOT_W, SLOT_H)

    def carry_in(self, line):
        with self.lock:
            self.carried.append(line)
            self.count += 1
            self.write_lines(self.carried_path, self.carried, CARRIED[2], CARRIED[3])

    # ---- movement
    def ms(self, base, backlog=0):
        return max(60, int(base / self.move_speed / (1 + backlog)))

    def move(self, a, to, ms, tag=None, arc=0):
        """Move a hand and (if given) the tag above its head together; returns when both have arrived."""
        x, y = to
        self.d.sprite(a["name"], to_x=x, to_y=y, ms=ms, arc=arc)
        if tag:
            self.d.sprite(a["name"] + "!", to_x=x + 5 - len(tag) // 2 - 1, to_y=y - 1, ms=ms, arc=arc)
        a["pos"] = to
        time.sleep(ms / 1000)

    def tag(self, a, text, at=None):
        x, y = at or (a["pos"][0] + 5 - len(text) // 2 - 1, a["pos"][1] - 1)
        self.d.sprite(a["name"] + "!", text=tagtext(text), win="", x=x, y=y, fg="auto", air=1, front=1)

    def untag(self, a):
        self.d.ipc("sprite_clear", name=a["name"] + "!")

    def wait_result(self, tid, timeout):
        end = time.time() + timeout
        with self.res_cv:
            while tid not in self.results and time.time() < end and not self.frozen.is_set():
                self.res_cv.wait(0.1)
            return self.results.get(tid)

    def under(self, p):
        x, y = SLOTS[p["slot"]]
        return (x + SLOT_W // 2 - 5, y + SLOT_H + 1)

    def hand_loop(self, a):
        while True:
            e = a["q"].get()
            try:
                self.errand(a, e, a["q"].qsize())
            except Exception as ex:                             # a closed window or a dropped socket: keep going
                print("errand failed:", ex, flush=True)

    def errand(self, a, e, backlog):
        p = self.place(e["place"])
        label = e["file"] or e["word"]
        fast = backlog > 8 or self.frozen.is_set()
        if fast:                                                # too far behind: the record is applied, the walk is skipped
            err = self.wait_result(e["id"], 0.5)
            self.finish(a, e, p, label, err, moved=False)
            return
        if e["k"] == "write":
            self.tag(a, label)                                  # Wib takes the change from CARRIED
            self.move(a, self.under(p), self.ms(1100, backlog), tag=label, arc=3)
        elif e["k"] == "search":
            for q in sorted(self.places.values(), key=lambda q: q["slot"]):
                self.move(a, self.under(q), self.ms(380, backlog), arc=1)
            self.move(a, self.under(p), self.ms(300, backlog), arc=1)
        else:
            self.move(a, self.under(p), self.ms(1000, backlog), arc=3)
        self.tag(a, e["word"] if e["k"] != "write" else label)
        err = self.wait_result(e["id"], 20 if backlog == 0 else 2)
        if err:
            label = "x " + e["word"]
            self.tag(a, label)
            self.cat_wow()
            hx, hy = a["pos"]
            for dx in (1, -1, 1, -1, 0):                        # a shake on the spot
                self.d.sprite(a["name"], x=hx + dx, y=hy)
                time.sleep(0.07)
        self.finish(a, e, p, label, err, moved=True, backlog=backlog)

    def finish(self, a, e, p, label, err, moved, backlog=0):
        k = e["k"]
        mark = {"read": "r", "search": "?", "write": "w"}[k] if not err else "x"
        verb = {"read": "read", "search": "looked", "write": "wrote"}[k] if not err else "failed"
        if k == "write" and not err:
            self.place_line(p, "w " + label)
        elif k == "read" and e["file"]:
            self.place_line(p, "r " + e["file"])
        elif err:
            self.place_line(p, "x " + e["word"])
        if moved and k != "write":
            self.tag(a, label if err else (e["file"] or e["word"]))
            self.move(a, a["home"], self.ms(1000, backlog), tag=label, arc=3)
        elif moved:
            self.untag(a)
            self.move(a, a["home"], self.ms(900, backlog), arc=3)
        self.untag(a)
        self.carry_in("%s %-7s %-19s %s" % (mark, verb, e["place"][:19], (e["file"] or e["word"])[:24]))

    # ---- Scramble
    def cat_wow(self):
        self.wow_until = time.time() + 3 / max(self.speed, 1)
        self.cat_set("wow")

    def cat_set(self, mode):
        if mode != self.cat_mode:
            self.cat_mode = mode
            self.d.sprite("cat", text=self.cat[mode], loop=1 if mode == "zz" else 0)

    def cat_loop(self):
        while True:
            time.sleep(0.25)
            now = time.time()
            if now < self.wow_until:
                continue
            idle = (now - self.last_event) * self.speed
            try:
                self.cat_set("zz" if idle > 25 else "sit")
            except OSError:
                pass

    # ---- events that are not errands
    def james(self, words):
        self.james_lines.append("> " + words)
        self.write_lines(self.james_path, self.james_lines, JAMES[2], JAMES[3])
        x, y = JAMES[0] + 3, JAMES[1] + 3
        name = "jtag"
        self.d.sprite(name, text=tagtext("james"), win="", x=x, y=y, fg="auto", air=1, front=1)
        tx, ty = CARRIED[0] + 2, CARRIED[1] + 2
        ms = self.ms(900)
        self.d.sprite(name, to_x=tx, to_y=ty, ms=ms, arc=4)
        threading.Timer(ms / 1000, lambda: (self.d.ipc("sprite_clear", name=name), self.carry_in("j james   %s" % words))).start()
        for a in (self.wob, self.wib):                         # a new message calls them back from his window
            if a["q"].empty() and a["pos"] != a["home"]:
                threading.Thread(target=self.move, args=(a, a["home"], self.ms(700)), daemon=True).start()

    def turn_end(self):
        """The session has stopped and waits for James: both stand at his window."""
        def go(a, spot):
            while not a["q"].empty():
                time.sleep(0.2)
            time.sleep(0.4)
            if a["q"].empty():
                self.move(a, spot, self.ms(1200), arc=2)
        jx, jy = JAMES[0] + JAMES[2] + 1, JAMES[1] - 2
        threading.Thread(target=go, args=(self.wob, (jx, jy)), daemon=True).start()
        threading.Thread(target=go, args=(self.wib, (jx + 12, jy)), daemon=True).start()

    def agent(self, e):
        n = "agent%d" % (len(self.agents) % 6)
        self.agents[e["id"]] = (n, e["word"])
        x, y = CARRIED[0] + CARRIED[2] - 6, CARRIED[1] - 1
        self.d.sprite(n, text="(·)", win="", x=x, y=y, fg="auto", air=1)
        self.d.sprite(n + "!", text=tagtext(e["word"]), win="", x=x - len(e["word"]) // 2, y=y - 1, fg="auto", air=1, front=1)
        ms = self.ms(2200)
        self.d.sprite(n, to_x=VIEW_W + 4, to_y=y - 6, ms=ms, arc=3)
        self.d.sprite(n + "!", to_x=VIEW_W + 4, to_y=y - 7, ms=ms, arc=3)
        self.carry_in("a sent    %s" % e["word"])

    def agent_back(self, tid, err):
        n, word = self.agents.pop(tid)
        x, y = CARRIED[0] + CARRIED[2] - 6, CARRIED[1] - 1
        label = ("x " if err else "") + word
        self.d.sprite(n, x=VIEW_W + 4, y=y - 6)
        self.d.sprite(n + "!", text=tagtext(label), x=VIEW_W + 4, y=y - 7)
        ms = self.ms(2200)
        self.d.sprite(n, to_x=x, to_y=y, ms=ms, arc=3)
        self.d.sprite(n + "!", to_x=x - len(label) // 2, to_y=y - 1, ms=ms, arc=3)

        def land():
            self.d.ipc("sprite_clear", name=n)
            self.d.ipc("sprite_clear", name=n + "!")
            self.carry_in("%s back    %s" % ("x" if err else "a", word))
            if err:
                self.cat_wow()
        threading.Timer(ms / 1000 + 0.6, land).start()

    def compact(self, words):
        """Forgetting: the hands set down what they carry at CARRIED, its lines go one by one, a two-line
        pile is left, and every place but the newest closes."""
        self.frozen.set()
        for a in (self.wob, self.wib):                         # pending errands are applied without walking
            while a["q"].qsize() > 0:
                time.sleep(0.1)
        time.sleep(0.3)
        cx, cy, cw, ch = CARRIED
        spots = [(cx - 12, cy + 8), (cx + cw + 1, cy + 8)]
        ts = [threading.Thread(target=self.move, args=(a, s, self.ms(900), None, 2)) for a, s in zip((self.wob, self.wib), spots)]
        [t.start() for t in ts]
        [t.join() for t in ts]
        for a in (self.wob, self.wib):
            self.untag(a)
        self.cat_set("sit")
        n = self.count
        with self.lock:
            lines = list(self.carried)
            while lines:
                lines.pop()
                self.write_lines(self.carried_path, lines, cw, ch)
                time.sleep(max(0.02, 0.12 / self.speed))
            self.carried = ["set down  %d things" % n, "kept      a summary, %d words" % words, ""]
            self.count = 0
            self.write_lines(self.carried_path, self.carried, cw, ch)
            keep = max(self.places, key=lambda k: self.places[k]["used"]) if self.places else None
            for name in sorted(self.places, key=lambda k: self.places[k]["used"]):
                if name != keep:
                    self.d.ipc("close_window", id=self.places.pop(name)["win"])
                    time.sleep(max(0.1, 0.45 / self.speed))
        time.sleep(1.0)
        for a in (self.wob, self.wib):
            self.move(a, a["home"], self.ms(900), arc=2)
        self.frozen.clear()

    def dispatch(self, e):
        self.last_event = time.time()
        k = e["k"]
        if k == "result":
            if e["id"] in self.agents:
                self.agent_back(e["id"], e["err"])
            with self.res_cv:
                self.results[e["id"]] = e["err"]
                self.res_cv.notify_all()
        elif k in ("read", "search"):
            self.wob["q"].put(e)
        elif k == "write":
            self.wib["q"].put(e)
        elif k == "agent":
            self.agent(e)
        elif k == "james":
            self.james(e["words"])
        elif k == "turn_end":
            self.turn_end()
        elif k == "compact":
            self.compact(e["words"])

    def start(self):
        self.setup()
        for a in (self.wob, self.wib):
            threading.Thread(target=self.hand_loop, args=(a,), daemon=True).start()
        threading.Thread(target=self.cat_loop, daemon=True).start()


# ------------------------------------------------------------------ sources

def newest(d):
    fs = glob.glob(os.path.join(d, "*.jsonl"))
    return max(fs, key=os.path.getmtime) if fs else None


def follow(target):
    """Yield records appended to the transcript; a directory switches to a newer *.jsonl when one appears."""
    path = newest(target) if os.path.isdir(target) else target
    f = open(path, encoding="utf-8")
    f.seek(0, 2)
    buf, checked = "", time.time()
    while True:
        line = f.readline()
        if line:
            buf += line
            if buf.endswith("\n"):
                try:
                    yield json.loads(buf)
                except ValueError:
                    pass
                buf = ""
            continue
        if os.path.isdir(target) and time.time() - checked > 5:
            checked = time.time()
            n = newest(target)
            if n and n != path:
                path, f = n, open(n, encoding="utf-8")
                f.seek(0, 2)
        time.sleep(0.1)


def replay(path, start, speed, end=None):
    from datetime import datetime
    last = None
    for i, line in enumerate(open(path, encoding="utf-8")):
        if i < start:
            continue
        if end is not None and i >= end:
            return
        try:
            rec = json.loads(line)
        except ValueError:
            continue
        ts = rec.get("timestamp")
        if ts:
            t = datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp()
            if last is not None and t > last:
                time.sleep(min(t - last, 12) / speed)
            last = max(t, last or t)
        rec["_line"] = i
        yield rec


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--sock", default="/tmp/wibwob_pan.sock")
    ap.add_argument("--transcript", help="a session .jsonl, or a directory: follow its newest .jsonl")
    ap.add_argument("--replay", help="play a past transcript instead of following one")
    ap.add_argument("--from", dest="start", type=int, default=0, help="first line of --replay")
    ap.add_argument("--to", dest="end", type=int, default=None, help="last line of --replay (exclusive)")
    ap.add_argument("--speed", type=float, default=1.0, help="--replay time and movement speed")
    ap.add_argument("--primers", default=os.environ.get("WWDOS_PRIMERS", os.path.join(HOME, "Repos/wibandwob-dos-onchain/stages/primers")),
                    help="folder with archangel-wib, archangel-wob, hyperpop-cat-sit, hyperpop-cat-wow, scramble-zz")
    ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args()
    if not a.replay and not a.transcript:
        ap.error("give --transcript or --replay")
    body = Body(Desk(a.sock), a.primers, speed=a.speed if a.replay else 1.0)
    body.start()
    src = replay(a.replay, a.start, a.speed, a.end) if a.replay else follow(os.path.expanduser(a.transcript))
    st = {}
    for rec in src:
        for e in events(rec, st):
            if a.verbose:
                print(rec.get("_line", ""), e, flush=True)
            body.dispatch(e)
    time.sleep(6)


if __name__ == "__main__":
    main()
