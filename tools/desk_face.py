#!/usr/bin/env python3
"""Drive the menu-bar kaomoji of a running WibWob-DOS desk: it blinks, reacts to the desk and talks aloud.

    python3 tools/desk_face.py run [--sock /tmp/wibwob_pan.sock] [--quiet]   watch the desk until stopped (Ctrl-C)
    python3 tools/desk_face.py narrate [--sock S] [--quiet]                  speak about the focused window as it changes
    python3 tools/desk_face.py say wib|wob "text" [--sock S]                 speak one line with a moving mouth
    python3 tools/desk_face.py sing FILE [SKIP] [--sock S]                   sing along to audio that is already playing
    python3 tools/desk_face.py reset [--sock S]                              give the slot back to the app

Rest face is ༼つ◕‿◕‿◕༽つ. While Wib talks the right eye is ⚆, while Wob talks the left eye is ⚆, and that voice's
mouth moves for as long as the macOS `say` process runs (Wib = Sandy, Wob = Grandpa, both English (UK)).
`run` polls cmd:get_state and cmd:look_glance: a window opening, closing, moving, taking focus or printing a new
last line changes the eyes, and opens and closes are spoken (at most one line every GAP seconds). --quiet keeps
the faces and drops the voices. The script writes the slot with cmd:chrome_set part=kaomoji.
"""
import json, random, socket, subprocess, sys, time, urllib.parse

SOCK = sys.argv[sys.argv.index("--sock") + 1] if "--sock" in sys.argv else "/tmp/wibwob_pan.sock"
QUIET = "--quiet" in sys.argv
VOICE = {"wib": "Sandy (English (UK))", "wob": "Grandpa (English (UK))"}
RATE = {"wib": "190", "wob": "165"}
GAP = 5.0
REST = "◕◕◕"


def ipc(cmd, **kv):
    parts = ["cmd:" + cmd] + [f"{k}={urllib.parse.quote(str(v), safe='')}" for k, v in kv.items()]
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(2)
    s.connect(SOCK)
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
    return out.decode("utf-8", "replace").strip()


def face(eyes=REST, mouth="‿"):
    ipc("chrome_set", part="kaomoji", text=f"༼つ{eyes[0]}{mouth}{eyes[1]}{mouth}{eyes[2]}༽つ")


# Mouth pools are the terminal films' (wibandwob-heartbeat scripts/termfilm/bits.py): one mouth per voice moves,
# Wib's left and round, Wob's right and pointed.
POOLS = {"wib": ["‿", "o", "ω", "u", "O", "◯", "ω"], "wob": ["‿", "v", "▿", "ᴧ", "ʌ", "▽", "▼", "△", "▲"]}


def talk_face(who):
    m = random.choice(POOLS[who])
    eyes, m0, m1 = ("◕◕⚆", m, "‿") if who == "wib" else ("⚆◕◕", "‿", m)
    ipc("chrome_set", part="kaomoji", text=f"༼つ{eyes[0]}{m0}{eyes[1]}{m1}{eyes[2]}༽つ")


def speak(who, text):
    """Say text in who's voice; that voice's mouth moves until the voice stops."""
    eyes = "◕◕⚆" if who == "wib" else "⚆◕◕"
    p = None if QUIET else subprocess.Popen(["say", "-v", VOICE[who], "-r", RATE[who], text])
    end = time.time() + (max(1.0, len(text) / 14) if QUIET else 60)
    i = 0
    while time.time() < end and (p is None or p.poll() is None):
        talk_face(who)
        time.sleep(0.12)
    face(eyes)
    time.sleep(0.3)
    face()


def sing(path, skip=0.0):
    """Move the mouths to the loudness of an audio file from SKIP seconds in, in step with the wall clock (start the
    player at the same moment). A mouth opens on each rise in level; the lead (the ⚆ eye) passes between Wib and Wob
    at each dip after two seconds, both sing on the loudest frames, and the eyes blink every few seconds."""
    import array, math
    raw = subprocess.run(["ffmpeg", "-v", "error", "-ss", str(skip), "-i", path, "-ac", "1", "-ar", "8000", "-f", "s16le", "-"],
                         capture_output=True, check=True).stdout
    pcm, hop = array.array("h", raw), 800  # 0.1 s frames
    rms = [math.sqrt(sum(x * x for x in pcm[i:i + hop]) / hop) for i in range(0, len(pcm) - hop, hop)]
    top = max(rms or [1]) or 1
    who, since, t0, blink = "wib", 0, time.time(), 3.0
    while True:
        t = time.time() - t0
        i = int(t * 10)
        if i >= len(rms):
            break
        near = rms[max(0, i - 6):i + 6]
        mean = sum(near) / len(near)
        if rms[i] < 0.03 * top:  # silence: rest
            face()
        elif t >= blink:
            face("―――")
            blink = t + random.uniform(2.5, 5.0)
        else:
            if rms[i] < 0.75 * mean and i - since > 20:
                who, since = ("wob" if who == "wib" else "wib"), i
            up = rms[i] > mean * 1.05
            both = rms[i] > 0.8 * top
            m0 = random.choice(POOLS["wib"][1:]) if up and (who == "wib" or both) else "‿"
            m1 = random.choice(POOLS["wob"][1:]) if up and (who == "wob" or both) else "‿"
            eyes = "⚆◕⚆" if both else ("◕◕⚆" if who == "wib" else "⚆◕◕")
            ipc("chrome_set", part="kaomoji", text=f"༼つ{eyes[0]}{m0}{eyes[1]}{m1}{eyes[2]}༽つ")
        time.sleep(max(0, (i + 1) / 10 - (time.time() - t0)))
    face()


KIND = [(".WKS", "spreadsheet"), ("BUDGET", "spreadsheet"), (".WPS", "letter"), ("MERGE", "form letter"),
        (".WDB", "database"), ("CLUB", "database"), ("BBS", "bulletin board"), ("ACCESS", "calculator"),
        ("SUITE", "file box")]
OPEN = {"wib": ["ooh, a {k}.", "a {k}... i want to touch it.", "hello {k}."],
        "wob": ["A {k} has opened.", "{k}. Noted.", "One more {k} on the desk."]}
CLOSE = {"wib": ["bye bye {k}.", "the {k} went dark."], "wob": ["The {k} is closed.", "{k} gone. The desk is lighter."]}
EMPTY = {"wib": ["so much room now."], "wob": ["The desk is empty."]}


def kind(title):
    t = title.upper()
    return next((k for pat, k in KIND if pat in t), title.lower() or "window")


def facts(lines):
    """What a Works window shows, as (key, wib line, wob line), most specific first. Read from its text rows."""
    import re
    out, body = [], "\n".join(lines)
    m = re.search(r"┌─+ ([A-Z][^─]+?) ─+┐", body)
    dlg = m.group(1) if m else ""
    if dlg and "List files" not in dlg:
        out.append(("dialog " + dlg, f"a box popped up... {dlg.lower()}.", f"The {dlg} box is open."))
    m = re.search(r"File name: \[([^·\]]*)", body)
    if m and m.group(1).strip():
        f = m.group(1).strip()
        out.append(("file " + f, f"{f.replace('.', ' dot ')}... pick that one.", f"The file name box holds {f.replace('.', ' dot ')}."))
    m = re.search(r"\(•\) ([^│]+?)\s*│", body)
    if m:
        out.append(("radio " + m.group(1), f"the dot sits on {m.group(1)}.", f"The list shows {m.group(1)}."))
    m = re.search(r"║\s+(\w+)\s+║", body)
    if m and dlg:
        out.append(("button " + m.group(1), f"enter will press {m.group(1)}.", f"The {m.group(1)} button is the default."))
    m = re.search(r"Chart\d+: (\w+)", body)
    if m:
        big = max(re.findall(r"(\w{3})\s+(\d+)%", body), key=lambda p: int(p[1]), default=None)
        tail = f" {big[0]} has the biggest share, {big[1]} percent." if big else ""
        out.append(("chart " + m.group(1), f"a {m.group(1).lower()} chart, all stripes and blocks.", f"A {m.group(1).lower()} chart is on screen.{tail}"))
    m = re.search(r"REPORT: ([^═]+?) ═", body)
    if m:
        pg = re.search(r"REPORT Pg (\d+)/(\d+)", body)
        out.append(("report " + m.group(1) + (pg.group(1) if pg else ""), f"the {m.group(1)} report, with little sums under each group.",
                    f"Report {m.group(1)}" + (f", page {pg.group(1)} of {pg.group(2)}." if pg else ".")))
    if re.search(r"\d+ \w+ ONLINE", body):
        rows = [l.strip("│░█↑↓ ") for l in lines[3:-3]]
        rows = [r for r in rows if r.strip()]
        head = rows[0] if rows else "nothing yet"
        last = rows[-1] if rows else ""
        out.append(("bbs " + head + last, f"the board says... {head.lower()}", f"The modem is online. The board waits at: {last}"))
    elif "OFFLINE" in body:
        out.append(("bbs offline", "the line is quiet.", "The modem is offline."))
    if "Calculator" in body:
        m = re.search(r"│ │\s+(-?[\d.,]+) │ │", body)
        if m:
            out.append(("calc " + m.group(1), f"the little window says {m.group(1)}!", f"The calculator shows {m.group(1)}."))
    m = re.search(r"Preview: page (\d+)/(\d+)", body)
    if m:
        out.append(("preview " + m.group(1), "a tiny grey page, how it will print.", f"Print preview, page {m.group(1)} of {m.group(2)}."))
    helpline = lines[-1].strip() if lines else ""
    if helpline:
        out.append(("help " + helpline, helpline.lower(), helpline))
    return out


def narrate():
    """Speak about the focused window whenever its text changes and then holds still for a second."""
    said, turn, prev, prev_id, still = set(), 0, None, None, 0
    face()
    while True:
        try:
            wins = json.loads(ipc("get_state"))["windows"]
            f = next((w for w in wins if w.get("focused")), None)
            lines = json.loads(ipc("look_read", id=f["id"]))["lines"] if f else []
        except (OSError, ValueError, KeyError):
            time.sleep(1)
            continue
        key = (f["id"] if f else None, "\n".join(lines))
        if key != prev:
            if prev is not None:
                face("○○○" if key[0] != prev[0] else "●●●")
            prev, still = key, 0
        else:
            still += 1
            if still == 2:
                new = [x for x in facts(lines) if (f["id"], x[0]) not in said]
                if key[0] != prev_id and f:          # a newly focused window always gets one line
                    new = new or facts(lines)[:1]
                prev_id = key[0]
                if new:
                    who = ("wib", "wob")[turn % 2]; turn += 1
                    said.update((f["id"], x[0]) for x in new)
                    speak(who, new[0][1 if who == "wib" else 2])
                    continue
            if random.random() < 0.06:
                face("---"); time.sleep(0.12)
            face()
        time.sleep(0.5)


def run():
    seen, lines, focus, quiet_since, last_said, turn = None, {}, None, time.time(), 0.0, 0
    queue = []
    face()
    while True:
        try:
            wins = {w["id"]: w for w in json.loads(ipc("get_state"))["windows"]}
            glance = {w["id"]: w.get("state", "") for w in json.loads(ipc("look_glance"))["windows"]}
        except (OSError, ValueError, KeyError):
            time.sleep(1)
            continue
        now = time.time()
        if seen is not None:
            for i in wins.keys() - seen.keys():
                queue.append((OPEN, kind(wins[i]["title"])))
                face("◉◉◉"); time.sleep(0.4)
            for i in seen.keys() - wins.keys():
                queue.append((CLOSE, kind(seen[i]["title"])) if wins else (EMPTY, ""))
                face("◎◎◎"); time.sleep(0.4)
            moved = [i for i in wins.keys() & seen.keys() if (wins[i]["x"], wins[i]["y"]) != (seen[i]["x"], seen[i]["y"])]
            f = next((i for i, w in wins.items() if w.get("focused")), None)
            typed = [i for i in glance if i in lines and glance[i] != lines[i]]
            if moved:   # eyes follow the window: left, middle or right third of the desk
                third = min(2, max(0, int(3 * wins[moved[0]]["x"] / 242)))
                face("".join("◉" if n == third else "◕" for n in range(3))); quiet_since = now
            elif f != focus:
                face("○○○"); time.sleep(0.35); face(); quiet_since = now
            elif typed:
                face("●●●"); time.sleep(0.25); face(); quiet_since = now
            elif now - quiet_since > 45:
                face("◡◡◡")                                   # nothing has happened for a while
            elif random.random() < 0.08:
                face("---"); time.sleep(0.12); face()         # blink
            else:
                face()
            focus = f
        if queue and now - last_said > GAP:
            table, k = queue.pop()
            queue.clear()                                      # one line per burst of events
            who = ("wib", "wob")[turn % 2]; turn += 1
            speak(who, random.choice(table[who]).format(k=k))
            last_said, quiet_since = time.time(), time.time()
        seen, lines = wins, glance
        time.sleep(0.4)


if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--") and x != SOCK]
    try:
        if a[:1] == ["say"] and len(a) == 3 and a[1] in VOICE:
            speak(a[1], a[2])
        elif a[:1] == ["sing"] and len(a) >= 2:
            sing(a[1], float(a[2]) if len(a) > 2 else 0.0)
        elif a[:1] == ["reset"]:
            ipc("chrome_set", part="kaomoji", text="")
        elif a[:1] == ["run"]:
            run()
        elif a[:1] == ["narrate"]:
            narrate()
        else:
            sys.exit(__doc__)
    except KeyboardInterrupt:
        ipc("chrome_set", part="kaomoji", text="")
