#!/usr/bin/env python3
"""Start, stop, drive and inspect the pan desk in a terminal a person can watch (Rex or Ghostty).

    python3 tools/desk_term.py up [--term rex|ghostty]   stop any pan desk, start one in its own window on the smallest display
    python3 tools/desk_term.py down                      stop every pan desk and remove the socket
    python3 tools/desk_term.py play <file.story>         stop the running story, play this one (log: /tmp/wwdos_story.log)
    python3 tools/desk_term.py check                     one desk, socket answers, pane is shown, figure colours match the desk
    python3 tools/desk_term.py look                      check, then the WWDOS window only: /tmp/wwdos_look.png and .txt

Terminal: --term, else WWDOS_TERM, else rex when REX_BLOCK is set, else ghostty. State: /tmp/wwdos_desk.json.
Run check and look after every up, and read the PNGs: colours differ between terminals and themes
(docs/development/terminals.md).
"""
import json, os, re, signal, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOCK, STATE, STOP = "/tmp/wibwob_pan.sock", "/tmp/wwdos_desk.json", "/tmp/wibwob_pan.stop"
ENV = {"WIBWOB_INSTANCE": "pan", "WWDOS_HOME": "/tmp/wibwob_pan.home", "WWDOS_BOOT": "0", "WWDOS_SLEEP_MS": "0",
       "WWDOS_RESTORE": "0", "WWDOS_MIDI": "off", "WWDOS_TR808_AUDIO": "0", "TVISION_MAX_FPS": "120"}
sys.path.insert(0, os.path.join(ROOT, "tools"))


def sh(*a):
    return subprocess.run(a, capture_output=True, text=True).stdout


def desks():
    """pids of every app with WIBWOB_INSTANCE=pan, and of every desk.sh loop that restarts one."""
    apps, loops = [], []
    for line in sh("ps", "eww", "-axo", "pid=,command=").splitlines():
        pid, _, cmd = line.strip().partition(" ")
        if "pan_wall/desk.sh" in cmd and "ps eww" not in cmd:
            loops.append(int(pid))
        elif "WIBWOB_INSTANCE=pan" in cmd and "/wwdos" in cmd.split(" ")[0]:
            apps.append(int(pid))
    return apps, loops


def state():
    try:
        return json.load(open(STATE))
    except (OSError, ValueError):
        return {}


def down():
    for p in sh("pgrep", "-f", "desk_story.py").split():
        os.kill(int(p), signal.SIGTERM)
    open(STOP, "w").close()
    apps, loops = desks()
    for p in loops + apps:                      # the loops first, so no loop starts a new app
        try: os.kill(p, signal.SIGTERM)
        except ProcessLookupError: pass
    end = time.time() + 8
    while time.time() < end and any(desks()):
        time.sleep(0.2)
    apps, loops = desks()
    for p in loops + apps:
        os.kill(p, signal.SIGKILL)
    if os.path.exists(SOCK):
        os.remove(SOCK)
    st = state()
    if st.get("term") == "rex" and st.get("block"):
        subprocess.run(["rex", "window", "close", "-s", st["block"], st.get("window", "")], capture_output=True)
    for f in (STATE, STOP):
        if os.path.exists(f): os.remove(f)
    print("down: no pan desk running")


def pick_term(argv):
    if "--term" in argv:
        return argv[argv.index("--term") + 1]
    return os.environ.get("WWDOS_TERM") or ("rex" if os.environ.get("REX_BLOCK") else "ghostty")


def own_window():
    """Move the new desk tab into its own Rex window. Rex accepts this only with Remote Control on
    (Rex > Settings > General); without it the desk stays a tab and this prints what to do."""
    app = next((l.split()[-1] for l in sh("rex", "client", "ls").splitlines() if " app " in l), None)
    r = subprocess.run(["rex", "-C", app or "", "do", "client.tab.move_to_new_window"], capture_output=True, text=True)
    if r.returncode:
        print("note the desk is a tab, not its own window: turn on Remote Control in Rex > Settings > General, "
              "or drag the WWDOS tab out to the small screen")
        return
    time.sleep(1)
    place_small()


def place_small():
    """Fill the smallest display with the WWDOS window. Needs Accessibility for the terminal that runs this."""
    js = ('ObjC.import("AppKit"); var s=$.NSScreen.screens, H=s.objectAtIndex(0).frame.size.height, b=null;'
          'for (var i=0;i<s.count;i++){var f=s.objectAtIndex(i).visibleFrame; if(!b||f.size.width*f.size.height<b.size.width*b.size.height) b=f}'
          '[b.origin.x, H-b.origin.y-b.size.height, b.size.width, b.size.height].join(",")')
    x, y, w, h = (int(float(v)) for v in sh("osascript", "-l", "JavaScript", "-e", js).strip().split(","))
    r = subprocess.run(["osascript", "-e", 'tell application "System Events" to tell process "Rex" to tell '
                        f'(first window whose name starts with "WWDOS") to set {{position, size}} to {{{{{x}, {y}}}, {{{w}, {h}}}}}'],
                       capture_output=True, text=True)
    if r.returncode:
        print("note could not place the window on the smallest display:", r.stderr.strip()[:120])


def up(argv):
    term = pick_term(argv)
    down()
    os.makedirs(ENV["WWDOS_HOME"], exist_ok=True)
    dream = os.path.join(ENV["WWDOS_HOME"], "DREAM")      # a person's desk, so it starts in dream colours until they turn them off
    if not os.path.exists(dream):
        with open(dream, "w") as f:
            f.write("on\n")
    env = [f"{k}={v}" for k, v in ENV.items()]
    cmd = ["env"] + env + [os.path.join(ROOT, "build/app/wwdos")]
    st = {"term": term}
    if term == "rex":
        out = json.loads(subprocess.run(["rex", "window", "new", "WWDOS", "-c", ROOT, "--json", "--"] + cmd,
                                        check=True, capture_output=True, text=True).stdout)
        st.update(block=out["block_ids"][0], window=out["window_id"])
        own_window()
    elif term == "ghostty":
        line = f"cd {ROOT} && " + " ".join(cmd)
        script = ('tell application "Ghostty"\n set cfg to new surface configuration\n'
                  f' set command of cfg to "/bin/zsh -c \'{line}\'"\n set font size of cfg to 11\n'
                  ' set w to new window with configuration cfg\n activate window w\nend tell')
        before = set(ghostty_windows())
        subprocess.run(["osascript", "-e", script], check=True)
        time.sleep(1)
        new = [w for w in ghostty_windows() if w not in before]
        if new:
            st.update(cgwin=new[0])
    else:
        sys.exit(f"unknown terminal {term!r}: rex or ghostty")
    json.dump(st, open(STATE, "w"))
    end = time.time() + 15
    while time.time() < end and not os.path.exists(SOCK):
        time.sleep(0.2)
    if not os.path.exists(SOCK):
        sys.exit("up: the desk did not open its socket in 15 s; read the pane")
    time.sleep(1)
    print(f"up: {term}", st.get("block", ""))
    return check()


def play(argv):
    if not argv:
        sys.exit("play <file.story>")
    for p in sh("pgrep", "-f", "desk_story.py").split():
        os.kill(int(p), signal.SIGTERM)
    time.sleep(0.5)
    log = open("/tmp/wwdos_story.log", "w")
    p = subprocess.Popen([sys.executable, os.path.join(ROOT, "tools/desk_story.py")] + argv, cwd=ROOT,
                         stdout=log, stderr=log, start_new_session=True)
    print("play: pid", p.pid, "log /tmp/wwdos_story.log")


SHADE = {"░": 1, "▒": 2, "▓": 3}


def rgb(c, pal):
    if c is None:
        return None
    if c.startswith("2;"):
        return tuple(int(v) for v in c.split(";")[1:4])
    n = int(c.split(";")[1])
    return pal[n] if pal and n < 16 else None


def colour_faults(vt, pal):
    """Figure cells on the bare desk whose background is not the colour the desk shade shows there."""
    bad, seen = {}, 0
    for row in vt.split("\n"):
        fg = bg = None
        cells = []
        for m in re.finditer(r"\x1b\[([0-9;:]*)m|\x1b[^\[]|([^\x1b])", row):
            if m.group(2) is None:
                p = m.group(1) or ""
                if p in ("", "0"): fg = bg = None
                for mm in re.finditer(r"(38|48)[;:](2[;:]\d+[;:]\d+[;:]\d+|5[;:]\d+)", p):
                    v = mm.group(2).replace(":", ";")
                    if mm.group(1) == "38": fg = v
                    else: bg = v
            else:
                cells.append((m.group(2), fg, bg))
        for i, (ch, f, b) in enumerate(cells):
            if ch in SHADE or ch == " " or b is None or not b.startswith("2;"):
                continue
            near = [c for c in cells[max(0, i - 3):i + 4] if c[0] in SHADE and c[2] and c[2].startswith("5;")]
            if not near:
                continue
            sch, sf, sb = near[0]
            F, B = rgb(sf, pal), rgb(sb, pal)
            if not F or not B:
                continue
            w = SHADE[sch]
            want = tuple((B[k] * (4 - w) + F[k] * w + 2) // 4 for k in range(3))
            got = rgb(b, pal)
            seen += 1
            # a window edge beside the desk also lands here; a figure cell differs from the desk by under 3
            if max(abs(want[k] - got[k]) for k in range(3)) > 2:
                bad[(got, want)] = bad.get((got, want), 0) + 1
    return seen, bad


def probe(block, pal):
    """Put a one-cell figure on a bare desk cell and read back its background. Returns (got, want) RGB or None."""
    from desk_actors import Desk
    D = Desk(SOCK)
    view = json.loads(D.ipc("pan_state"))["view"]
    rows = sh("rex", "capture", "-s", block, "-b", block).split("\n")
    spot = next(((m.start() + 4, r) for r, row in enumerate(rows) if r > 0 for m in [re.search("▒{9}", row)] if m), None)
    if not spot or not pal:
        return None
    D.ipc("sprite", name="~probe", text="+", win="", x=view["x"] + spot[0], y=view["y"] + spot[1] - 1, air=2)
    time.sleep(0.6)
    vt = sh("rex", "capture", "-s", block, "-b", block, "--format=vt").split("\n")
    D.ipc("sprite_clear", name="~probe")
    row = vt[spot[1]] if spot[1] < len(vt) else ""
    m = re.search(r"48[;:]2[;:](\d+)[;:](\d+)[;:](\d+)[^+]*\+", row)
    want = tuple((pal[4][k] * 2 + pal[7][k] * 2 + 2) // 4 for k in range(3))   # the desk is ▒ of colour 7 on colour 4
    return (tuple(int(v) for v in m.groups()) if m else None), want


def check():
    ok = True
    def say(good, text):
        nonlocal ok
        ok = ok and good
        print(("ok   " if good else "FAIL ") + text)
    apps, loops = desks()
    say(len(apps) == 1 and not loops, f"one pan desk, no restart loop (apps {apps}, loops {loops})")
    if not apps:
        return 1
    try:
        from desk_actors import Desk
        j = json.loads(Desk(SOCK).ipc("sprite_state"))
    except Exception as e:
        say(False, f"socket {SOCK} answers ({e})")
        return 1
    say(True, f"socket answers, {len(j['sprites'])} figures")
    say(j.get("palette") == "terminal", f"the app has the terminal's 16 colours (palette: {j.get('palette')})")
    tp = [h.lstrip("#") for h in j.get("term_palette", "").split(",") if h]
    pal = [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for h in tp] if len(tp) == 16 else None
    st = state()
    if st.get("term") == "rex" and st.get("block"):
        size = json.loads(sh("rex", "block", "call", "-s", st["block"], "-b", st["block"], "size") or "{}")
        say(size.get("columns", 0) >= 120, f"the pane is shown at a usable size ({size.get('columns')}x{size.get('rows')}; "
            "80x24 means the tab is not on screen)")
        vt = sh("rex", "capture", "-s", st["block"], "-b", st["block"], "--format=vt")
        seen, bad = colour_faults(vt, pal)
        # Window edges and shadows also sit beside the desk, so this is a list to read, not a fault.
        print(f"note {seen} coloured cells beside the desk shade"
              + "".join(f"; {n} are #{'%02x%02x%02x' % g}" for (g, w), n in bad.items()))
        pr = probe(st["block"], pal)
        if pr:
            got, want = pr
            say(got is not None and max(abs(got[k] - want[k]) for k in range(3)) <= 2,
                f"a figure cell on the bare desk takes the desk's colour (cell {got}, desk {want})")
        if pal:
            white, black = pal[15], pal[0]
            print(f"note this terminal draws colour 15 as #{'%02x%02x%02x' % white} and colour 0 as #{'%02x%02x%02x' % black}")
    else:
        print("note no pane capture for this terminal: look at the screenshots")
    return 0 if ok else 1


def ghostty_windows():
    """CoreGraphics ids of Ghostty's normal windows, front first."""
    js = ('ObjC.import("CoreGraphics"); var l=ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(0,0)));'
          'l.filter(function(x){return x.kCGWindowOwnerName=="Ghostty" && x.kCGWindowLayer==0})'
          '.map(function(x){return x.kCGWindowNumber}).join(" ")')
    return sh("osascript", "-l", "JavaScript", "-e", js).split()


def ghostty_raise(wid):
    """Bring the desk's Ghostty window to the front: Ghostty stops drawing a covered window, so its capture is blank."""
    js = ('ObjC.import("CoreGraphics"); var l=ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(0,0)));'
          'var w=l.filter(function(x){return x.kCGWindowNumber==%s})[0]; w ? w.kCGWindowBounds.X+","+w.kCGWindowBounds.Y : ""' % wid)
    pos = sh("osascript", "-l", "JavaScript", "-e", js).strip()
    if pos:
        x, y = (int(float(v)) for v in pos.split(","))
        subprocess.run(["osascript", "-e", 'tell application "System Events" to tell process "Ghostty" to perform action '
                        f'"AXRaise" of (first window whose position is {{{x}, {y}}})', "-e",
                        'tell application "Ghostty" to activate'], capture_output=True)
        time.sleep(1)


def look():
    """Photograph the WWDOS window only (never a whole display: other apps are private). Text capture as fallback."""
    rc = check()
    js = ('ObjC.import("CoreGraphics"); var l=ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(0,0)));'
          'var w=l.filter(function(x){return x.kCGWindowOwnerName=="Rex" && String(x.kCGWindowName||"").indexOf("WWDOS")==0})[0];'
          'w ? String(w.kCGWindowNumber) : ""')
    wid = subprocess.run(["osascript", "-l", "JavaScript", "-e", js], capture_output=True, text=True).stdout.strip()
    if state().get("term") == "ghostty":
        wid = str(state().get("cgwin", ""))
        if wid in ghostty_windows():
            ghostty_raise(wid)
        else:
            wid = ""
    if wid.isdigit():
        f = "/tmp/wwdos_look.png"
        subprocess.run(["screencapture", "-x", "-o", "-l", wid, f])
        subprocess.run(["sips", "-Z", "1800", f, "--out", f], capture_output=True)
        print("look:", f)
    else:
        print("note no desk window found (hidden, a tab, or a Ghostty desk started before cgwin was recorded); text capture only")
    try:
        txt = sh("rex", "capture", "-b", json.load(open("/tmp/wwdos_desk.json"))["block"])
        open("/tmp/wwdos_look.txt", "w").write(txt)
        print("look: /tmp/wwdos_look.txt", f"({len(txt.splitlines())} rows)")
    except Exception as e:
        print("note no text capture:", str(e)[:100])
    return rc


def main():
    verb, rest = (sys.argv[1:2] or ["help"])[0], sys.argv[2:]
    if verb == "up": sys.exit(up(rest))
    if verb == "down": sys.exit(down())
    if verb == "play": sys.exit(play(rest))
    if verb == "check": sys.exit(check())
    if verb == "look": sys.exit(look())
    print(__doc__)


if __name__ == "__main__":
    main()
