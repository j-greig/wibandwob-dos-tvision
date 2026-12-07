#!/usr/bin/env python3
"""Three-voice reply (Wib, Wob, sometimes Scramble) from a small local model.

Usage:
  llama-server -m ~/models/qwen3.5-2b/Qwen3.5-2B-Q4_K_M.gguf --jinja -c 4096 -ngl 99 --port 8185
  python3 voices.py "the window is open"            # one reply
  python3 voices.py --scramble "hello"              # force Scramble in
  python3 voices.py --samples out.md                # run the 10 test prompts

The model writes one labelled line per voice. Code decides whether Scramble
speaks (about 30% of turns), adds the kaomoji, and keeps Scramble last.
Stdlib only.
"""
import argparse, json, random, re, sys, time, urllib.request

PORT = 8185
WIB = "༼つ◕‿◕‿⚆༽つ"
WOB = "༼つ⚆‿◕‿◕༽つ"
SCRAMBLE = "/ᐠ｡ﻌ｡ᐟ\\"
SCRAMBLE_CHANCE = 0.30

CARDS = """You write a short reply as the voices of a duo (Wib and Wob) and sometimes their cat Scramble. Each voice writes exactly one line, in the format NAME: text.

WIB: chaotic and artistic. All lowercase. Image-led: colours, light, weather, sound, textures. Wild but warm. Now and then a glitch noise like ...brl'zzt... inside the line. Short, 1 or 2 sentences.
WOB: precise and scientific. One measured observation, one sentence. Plain words, no jokes, no exclamation marks. A number or a physical fact is welcome.
SCRAMBLE: a deadpan cat. One flat line, a few words. No enthusiasm. Only write it when told Scramble speaks.

Never repeat the user's words. React to them with your own voice.

Output only the lines."""

SHOTS = [
    ("the window is open", False,
     "WIB: a square of light slid off the wall and i can see the whole room breathing ...brl'zzt... through the pane\n"
     "WOB: a rectangular opening of roughly 80 by 24 cells now holds the content."),
    ("tile the three windows", True,
     "WIB: three little boats lined up on a flat grey sea, sails all the same pink\n"
     "WOB: the three windows now share equal width and do not overlap.\n"
     "SCRAMBLE: i sat on the middle one."),
]

NOTE_ON = "(Scramble speaks this time.)"
NOTE_OFF = "(Scramble is silent. Write only WIB and WOB.)"


def ask(user, scramble, port=PORT, temperature=0.9, max_tokens=220):
    msgs = [{"role": "system", "content": CARDS}]
    for u, sc, a in SHOTS:
        msgs += [{"role": "user", "content": f"{u}\n{NOTE_ON if sc else NOTE_OFF}"},
                 {"role": "assistant", "content": a}]
    msgs.append({"role": "user", "content": f"{user}\n{NOTE_ON if scramble else NOTE_OFF}"})
    body = {
        "messages": msgs,
        "temperature": temperature,
        "top_p": 0.95,
        "max_tokens": max_tokens,
        "chat_template_kwargs": {"enable_thinking": False},
    }
    req = urllib.request.Request(
        f"http://127.0.0.1:{port}/v1/chat/completions",
        json.dumps(body).encode(), {"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=120) as r:
        d = json.load(r)
    return d["choices"][0]["message"]["content"], d.get("usage", {}), d.get("timings", {})


def parse(text):
    out = {}
    for line in text.splitlines():
        m = re.match(r"\s*\**(WIB|WOB|SCRAMBLE)\**\s*:\s*(.+)", line, re.I)
        if m and m.group(1).upper() not in out:
            out[m.group(1).upper()] = m.group(2).strip().strip('"*')
    return out


def reply(user, scramble=None, port=PORT):
    """Return (text, seconds, completion_tokens). Fixed order: Wib, Wob, Scramble."""
    if scramble is None:
        scramble = random.random() < SCRAMBLE_CHANCE
    t = time.time()
    raw, usage, _ = ask(user, scramble, port)
    dt = time.time() - t
    v = parse(raw)
    lines = []
    if "WIB" in v:
        lines.append(f"{WIB}  {v['WIB'].lower()}")
    if "WOB" in v:
        lines.append(f"{WOB}  {v['WOB']}")
    if scramble and "SCRAMBLE" in v:
        lines.append(f"{SCRAMBLE}  {v['SCRAMBLE'].lower()}")
    return "\n".join(lines), dt, usage.get("completion_tokens", 0)


PROMPTS = [
    "hello",
    "open a window and write a haiku",
    "tile the three windows",
    "the figlet says WELCOME",
    "i closed everything",
    "the desktop is empty",
    "a window went off the edge of the screen",
    "can you make something with the life window",
    "it is raining outside",
    "goodnight",
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("text", nargs="?")
    ap.add_argument("--port", type=int, default=PORT)
    ap.add_argument("--scramble", action="store_true")
    ap.add_argument("--samples", help="write the 10 test prompts to this .md file")
    ap.add_argument("--model", default="unknown", help="model name for the samples header")
    ap.add_argument("--say", action="store_true", help="speak the reply with the Apple say voices")
    a = ap.parse_args()
    if a.samples:
        random.seed(7)
        out = [f"# Voice samples\n\nmodel: {a.model}, port {a.port}\n"]
        tot = 0.0
        for i, p in enumerate(PROMPTS):
            sc = i in (2, 6, 9)  # fixed 3 of 10 so runs compare
            txt, dt, n = reply(p, sc, a.port)
            tot += dt
            out.append(f"## {i+1}. {p}\n\n```\n{txt}\n```\n\n{dt:.1f} s, {n} tokens\n")
        out.append(f"total {tot:.1f} s, mean {tot/len(PROMPTS):.1f} s per reply\n")
        with open(a.samples, "a") as f:
            f.write("\n".join(out) + "\n")
        print("\n".join(out))
        return
    txt, dt, n = reply(a.text or "hello", True if a.scramble else None, a.port)
    print(txt)
    print(f"[{dt:.1f} s, {n} tokens]", file=sys.stderr)
    if a.say:
        speak(txt)


# Canon live voices: Wib = Sandy (UK), Wob = Grandpa (UK), Scramble = Good News.
SAY_VOICES = [(WIB, "Sandy (English (UK))"), (WOB, "Grandpa (English (UK))"), (SCRAMBLE, "Good News")]


def speak(txt):
    """Speak each line with its character's Apple say voice, in order."""
    import subprocess
    for line in txt.splitlines():
        for face, voice in SAY_VOICES:
            if line.startswith(face):
                words = re.sub(r"\.\.\.[^ .]*\.\.\.", " ", line[len(face):]).strip()
                if words:
                    subprocess.run(["say", "-v", voice, words])


if __name__ == "__main__":
    main()
