#!/usr/bin/env python3
"""Any window can talk (docs/voices.md): say, reading a window, one voice at a time, the mark, hush.

Starts its own silent desktops (tmux -L <name>, socket /tmp/wibwob_<name>.sock) and stops them after. The voice is
tests/resident/fake_say.py; the last part uses the small voice when voice/wibwob-voice.bin is here
(node tools/voice/fetch_voice.mjs) and says so when it is not. About 25 s.
Binary: WWDOS_BIN or build-resident/app/wwdos. Name: SPEAK_TEST_NAME (default speaktest).
"""

import os
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from resident_lib import NO_LLM, REPO, SYS_PATH, Desk, Results, wait  # noqa: E402

NAME = os.environ.get("SPEAK_TEST_NAME", "speaktest")
SAY = os.path.join(REPO, "tests", "resident", "fake_say.py")
SMALL = os.path.join(REPO, "voice", "wibwob-voice.bin")
R = Results()


def desk(suffix="", **env):
    return Desk(NAME + suffix, cols=110, rows=32,
                env={**NO_LLM, "WWDOS_SOUND_OUT": "null", "WIBWOB_TTS": "1", **env}).start()


def heard(d, seconds=30):
    return [h for h in d.j("hear", seconds=seconds, of="voice")["heard"] if "note" not in h]


def quiet(d, timeout=20):
    return wait(lambda: not d.j("say", action="state")["talking"], timeout)


def queue():
    log = f"/tmp/wibwob_{NAME}_say.log"
    if os.path.exists(log):
        os.remove(log)
    d = desk(WWDOS_SAY=SAY, FAKE_SAY_LOG=log)
    try:
        a = d.editor(4, 4, 46, 12, "notes")
        b = d.editor(56, 14, 44, 12, "letter")

        print("\n[say] a window says a line")
        r = d.j("say", text="Hello there.", id=a, actor="wob", source="resident")
        R.check(r["ok"] and r["talking"], f"taken: {r}")
        now = wait(lambda: d.j("say", action="state").get("now"), 5, 0.03)
        R.check(now and now["who"] == "wib" and now["window"] == a, f"Wib unless told: {now}")
        time.sleep(0.1)
        s = d.screen()
        R.check(s[16][6] in "♪♫", f"a note on the frame that talks: {s[16][:20]!r}")
        cap = d.j("exec_command", name="sound", action="capture", ms=400)
        R.check(cap["peak"] > 3000, f"it is on the desk's sound stream: peak {cap['peak']}")
        quiet(d)
        time.sleep(0.1)
        R.check(not any(c in "".join(d.screen()) for c in "♪♫"), "the note goes when it stops")
        acts = [x for x in d.j("acts", limit=50)["acts"] if x["what"].startswith("say")]
        R.check(acts and acts[-1]["actor"] == "wob" and "Hello there." in acts[-1]["what"], f"the log says who asked: {acts[-1:]}")
        R.check('wib said "Hello there."' in d.j("hear", seconds=20)["summary"], "a resident hears it as speech")

        print("\n[two] Wib and Wob take turns")
        d.ipc("say", text="Wib: Are you there?\nWob: Yes, I am here.\n**Wib** Good.", id=b)
        quiet(d)
        h = heard(d)[1:]
        R.check([(x["who"], x["word"]) for x in h] == [("wib", "Are you there?"), ("wob", "Yes, I am here."), ("wib", "Good.")],
                f"named lines take their voice: {[(x['who'], x['word']) for x in h]}")
        R.check(all(q["at_ms"] >= p["at_ms"] + p["dur_ms"] for p, q in zip(h, h[1:])), "and never at once")
        R.check([x.split("|")[0].split()[0] for x in open(log)] == ["Sandy", "Sandy", "Grandpa", "Sandy"], "Sandy is Wib, Grandpa is Wob")

        print("\n[read] a window reads itself")
        d.ipc("send_text", id=b, content="Café – it’s “late”.\n┌────┐\n│ .. │\n└────┘\nGo home `now` ◕‿◕.")
        d.ipc("say", id=b, who="wob")
        quiet(d)
        h = heard(d)[4:]
        R.check([x["word"] for x in h] == ['Cafe , it\'s "late".', "Go home now ."] and all(x["who"] == "wob" for x in h),
                f"its words, without the drawing: {[x['word'] for x in h]}")
        g = d.j("open_tr808")["id"]
        R.check(d.j("say", id=g)["ok"], "a window with no text says what it is")
        w = wait(lambda: heard(d)[6:], 6)
        R.check(w and w[0]["window"] == g and "808" in w[0]["word"], f"{w and w[0]['word']}")

        print("\n[hush] stop, close, off")
        d.ipc("say", action="stop")
        t = d.j("say", action="state")
        R.check(not t["talking"] and t["waiting"] == 0, "stop empties the queue")
        time.sleep(0.3)
        R.check(d.j("exec_command", name="sound", action="capture", ms=150)["peak"] == 0, "and is silent at once")
        d.ipc("say", id=a, text="One long sentence that is to be cut off in the middle. And another one after that.")
        d.ipc("say", id=b, text="Still here.")
        wait(lambda: d.j("say", action="state").get("now"), 5, 0.03)
        d.ipc("close_window", id=a)
        quiet(d)
        words = [x["word"] for x in heard(d)]
        R.check(words[-1] == "Still here." and "And another one after that." not in words, "a closed window stops; the next goes on")
        d.ipc("say", action="off")
        R.check("off" in d.ipc("say", text="no"), "off refuses")
        d.ipc("say", action="on")

        print("\n[no] what it will not say")
        for kv, why in (({"text": "hi", "who": "niff"}, "who"), ({"text": "┌──┐"}, "no words"), ({"id": "w99"}, "no window"),
                        ({"text": "word " * 1400}, "too much"), ({"text": "hi", "who": "scramble"}, "no voice"), ({"action": "x"}, "action")):
            r = d.ipc("say", **kv)
            R.check(r.startswith("err") and why in r, f"{r}")
        d.ipc("say", text="-o /tmp/wibwob_speak_never.wav -v x")
        quiet(d)
        R.check(not os.path.exists("/tmp/wibwob_speak_never.wav") and heard(d)[-1]["word"].startswith("-o"), "words are never options")
        R.check(d.alive(), "the desktop is up")
    finally:
        d.stop()


def small():
    print("\n[small] the small voice, with no say on the machine")
    node = shutil.which("node")
    if not (node and os.path.exists(SMALL)):
        print("  not run: needs node and voice/wibwob-voice.bin (node tools/voice/fetch_voice.mjs)")
        return
    d = desk("b", PATH=os.path.dirname(node) + ":" + SYS_PATH, WWDOS_VOICE="small", WWDOS_SAY="")
    try:
        r = d.j("say", text="Wib: Hello, I am a window.\nWob: And I am the other one.")
        R.check(r["engine"] == "small", f"in use: {r['engine']}")
        quiet(d)
        h = heard(d)
        R.check([x["who"] for x in h] == ["wib", "wob"] and all(900 < x["dur_ms"] < 3000 for x in h), f"both speak: {[x['dur_ms'] for x in h]} ms")
        hz = {w: d.j("exec_command", name="voice", action="render", who=w, word="hello", note="A-3")["spoken_hz"] for w in ("wib", "wob")}
        R.check(hz["wib"] > 1.4 * hz["wob"] > 100, f"Wib is higher than Wob: {hz}")
        d.j("synth", action="open")
        R.check(d.j("synth", action="sing", words="ma ri a", notes="C-4 E-4 G-4", who="wob")["ok"], "it sings too")
    finally:
        d.stop()


def none():
    print("\n[none] no voice at all")
    d = desk("c", WWDOS_SAY="/nowhere/say")
    try:
        R.check("no voice" in d.ipc("say", text="hello"), "says what is missing")
        R.check(d.j("say", action="state")["engine"] == "none" and d.alive(), "and carries on")
    finally:
        d.stop()


if __name__ == "__main__":
    queue()
    small()
    none()
    print(f"\n{R.passed} passed, {R.failed} failed")
    sys.exit(1 if R.failed else 0)
