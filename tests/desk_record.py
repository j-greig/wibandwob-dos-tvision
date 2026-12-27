#!/usr/bin/env python3
"""Writes down what a desktop answers, so two builds can be compared with diff.

    python3 tests/desk_record.py build/app/wwdos /tmp/after.txt [name]

Covers the command list, the window types, the menus, every command called with no parameters and
with a wrong window id, every spawnable window (default and given bounds), windows opened from the
menus, the paint and text commands, and a workspace saved, closed and opened again. The desk's clock is
stopped and its dice are seeded, so nothing moves between two questions; what still differs by the hour or
by chance (clock times, counters, paths, made-up ids) is masked. tests/views/view_frames.cpp compares what the animated windows draw.
"""
import json
import os
import re
import shutil
import sys
import tempfile
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "resident"))
from resident_lib import Desk  # noqa: E402

# Commands that wait, sleep, end the self, write where a person keeps things, or answer with the time.
SKIP = {"person_wait", "room_wait", "residents_sleep", "residents_wake", "rex_event", "open_rex", "resident_selftest",
        "wibwob_ask", "scramble_say", "get_life", "save_workspace", "screenshot", "residents_will", "acts", "get_self",
        "acts_history", "person_events", "look_changes", "resident_own_time", "hear", "guestbook_open", "logbook_open",
        "help", "scramble_pet", "mosh_status", "resident_status", "look_glance", "look_read", "look_study", "terminal_status", "inject_command", "open_backrooms_tv", "desk_status",
        "sound", "synth", "tr808", "standing",
        # In the order of the second things happened in, or counted by it; or by another process: test_find.py, test_desk_senses2.py and
        # test_desk_ahead.py cover them.
        "find", "look_back", "came_back", "desk_ahead",
        # The wild grows by the world's clock, whatever the desk's own says; tests/resident/test_wild.py covers it.
        "wild", "wild_state", "wild_home", "wild_clear", "wild_loose", "wild_cross", "wild_visit", "wild_harvest",
        # Closing her window crashes builds from before app/scramble_view.h onGone; tests/resident/test_desk_keeps.py covers it.
        "open_scramble", "scramble_expand"}
MASK = [(r"desk-\d{4}-\d\d-\d\d-\d{4}", "desk-<time>"), (r"\d{4}-\d\d-\d\d[T ]\d\d:\d\d(:\d\d)?(\.\d+)?Z?", "<time>"), (r"\b\d\d:\d\d(:\d\d)?\b", "<clock>"),
        (r'"times":\[[^\]]*\]', '"times":[]'),
        (r'"(\w+_ms|\w+_us|\w+_ms_avg|frames|bytes|length|ms|t|at|age_ms|ago_ms|seq|since|last_us|max_us|ticks|shards|lag|ring_frames|ring_bytes|captured|uptime_s|pid|next|now|last|act|cursor|layouts|runs|hour|sun)":-?[\d.]+', r'"\1":0'),
        (r'"lag_map":"\w+"', '"lag_map":""'),
        (r'\b[0-9a-f]{16}\b|"id":"[0-9a-f]{8}(?=\d{3}")', "<made up>"),    # a post, a board, a thing that crosses: named by chance
        (r'"(when|score|seconds|time)":-?[\d.]+', r'"\1":0'),
        (r"\bw\d+\b", "w#"), (r"\d{8}[_-]\d{4,6}", "<stamp>"), (r"frame \d+", "frame N"), (r"(/tmp/|%2Ftmp%2F)[\w./%-]+", "<tmp>"),
        (r'("mode":"falling".*?"y":)\d+', r"\1#"), (r"and \d+ more", "and # more")]


def main():
    binary, out = sys.argv[1], sys.argv[2]
    name = sys.argv[3] if len(sys.argv) > 3 else f"record{os.getpid()}"
    lines = []

    def say(what, answer):
        for pattern, instead in MASK:
            answer = re.sub(pattern, instead, answer)
        lines.append(f"## {what}\n{answer}")

    # An empty PATH entry for the claude CLI: no window here may call a model.
    path = ":".join(p for p in os.environ["PATH"].split(":") if not os.path.exists(os.path.join(p, "claude")))
    homes, desk = [], []

    def begin():
        """A desk that has never woken; the one before it is stopped."""
        if desk:
            desk.pop().stop()
        homes.append(tempfile.mkdtemp(prefix="record-home-"))
        d = Desk(f"{name}{len(homes)}", binary, env={"WWDOS_HOME": homes[-1], "PATH": path, "WWDOS_SOUND_OUT": "null", "WWDOS_RATE": "0", "WWDOS_SEED": "7"}).start()
        desk.append(d)
        ask = d.ipc

        def ipc(cmd, **kv):                  # what an answer sets going has ended before the next question
            answer = ask(cmd, **kv)
            ask("desk_step", ms=20)
            return answer
        d.ipc = ipc
        return d

    d = begin()
    try:
        caps = d.ipc("get_capabilities")
        say("get_capabilities", caps.replace("},{", "},\n{"))
        say("get_window_types", d.ipc("get_window_types").replace("},{", "},\n{"))
        say("menus", d.ipc("resident_menu").replace("},{", "},\n{"))
        say("get_canvas_size", d.ipc("get_canvas_size"))

        def windows():
            return [{**w, "title": "<the shell's>"} if w["type"] == "terminal" else w for w in d.state()["windows"]]

        def clear():
            d.ipc("close_all")

        names = [c["name"] for c in json.loads(caps)["commands"]] + [
            "create_window", "move_many", "resize_window", "send_text", "send_figlet", "import_state", "room_chat_pending",
            "room_chat_display_name", "browser_fetch", "gen_lab", "exec_command", "no_such_command", "open_workspace"]
        for c in names:
            if c in SKIP:
                continue
            say(f"{c} (no parameters)", d.ipc(c))
            if c.startswith(("open_", "new_")):
                say(f"{c}: windows", json.dumps(windows()))
            say(f"{c} (wrong id)", d.ipc(c, id="w9999", x=1, y=1, x0=1, y0=1, x1=2, y1=2, width=20, height=8, w=2, h=2,
                                         text="hi", content="hi", action="info", colour="blue", title="t", on="1", font="standard"))
            clear()

        # The commands above left every weather, load and creature on, and they push windows about: a new desk for the rest.
        d = begin()
        for t in json.loads(d.ipc("get_window_types"))["window_types"]:
            if not t["spawnable"] or t["type"] == "backrooms_tv":   # opens a dialog without a channel
                continue
            extra = {"path": "modules/example-primers/primers/" + sorted(os.listdir("modules/example-primers/primers"))[0],
                     "text": "HELLO"}
            for label, bounds in (("default", {}), ("bounds", {"x": 7, "y": 3, "w": 60, "h": 20}), ("small", {"x": 1, "y": 1, "w": 5, "h": 3})):
                say(f"create {t['type']} {label}", d.ipc("create_window", type=t["type"], **extra, **bounds))
                say("  windows", json.dumps(windows()))
            clear()

        # The menus' own way of opening windows: a command number in the event queue.
        safe = [100, 102, 103, 104, 105, 108, 106, 107, 113, 119, 130, 131, 132, 134, 135, 136, 138, 150, 151, 152, 153, 154,
                155, 156, 148, 149, 160, 161, 170, 213, 214, 215, 216, 217, 219, 232, 234, 290, 9965,
                140, 141, 142, 143, 144, 146, 260, 263, 270, 271, 271]
        for cmd in safe:
            say(f"menu command {cmd}", d.ipc("inject_command", command=cmd, cmd_id=cmd))
            time.sleep(0.1)
            say("  windows", json.dumps(windows()))
            if cmd not in (140, 141, 142, 143, 144):
                clear()
        say("desktop", d.ipc("desktop_get"))
        for step in ("small", "tall", "gone"):   # Scramble's window goes round three states
            say(f"scramble {step}", d.ipc("open_scramble") + json.dumps(windows()))

        # Paint, by both doors.
        p = json.loads(d.ipc("create_window", type="paint", x=2, y=2, w=60, h=24))["id"]
        for via in (lambda c, **k: d.ipc(c, **k), lambda c, **k: d.ipc("exec_command", name=c, **k)):
            say("paint_cell", via("paint_cell", id=p, x=1, y=1, fg=4, bg=1))
            say("paint_cell defaults", via("paint_cell", id=p, x=2, y=1))
            say("paint_cell off", via("paint_cell", id=p, x=900, y=1))
            say("paint_text", via("paint_text", id=p, x=3, y=3, text="ascii artists", fg=14, bg=0))
            say("paint_line", via("paint_line", id=p, x0=0, y0=5, x1=20, y1=9))
            say("paint_line erase", via("paint_line", id=p, x0=0, y0=5, x1=5, y1=6, erase=1))
            say("paint_rect", via("paint_rect", id=p, x0=22, y0=4, x1=34, y1=10))
            say("paint_grid", via("paint_grid", id=p, x=1, y=12, w=3, h=1, cells="410205"))
            say("paint_export", via("paint_export", id=p))
            say("paint_export path", via("paint_export", id=p, path=f"/tmp/{name}.txt"))
            say("paint_clear", via("paint_clear", id=p))
            say("paint_export", via("paint_export", id=p))
        clear()

        # Text, figlet and the per-window commands.
        e = json.loads(d.ipc("create_window", type="text_editor", x=2, y=2, w=60, h=20, title="notes"))["id"]
        say("send_text", d.ipc("send_text", id=e, content="one\ntwo", mode="replace"))
        say("send_text base64", d.ipc("send_text", id=e, content="base64:dGhyZWU=", mode="append"))
        say("send_figlet", d.ipc("send_figlet", id=e, text="hi", font="small", width=40))
        say("window_text", d.ipc("window_text", id=e))
        f = json.loads(d.ipc("create_window", type="figlet_text", text="wib", font="small", x=20, y=5, w=40, h=10))["id"]
        for c, kv in (("figlet_set_text", {"text": "wob"}), ("figlet_set_font", {"font": "slant"}),
                      ("figlet_set_color", {"fg": "#ff0000", "bg": "#000000"}), ("window_shadow", {"on": "0"}),
                      ("window_title", {"title": "a new name"}), ("window_colour", {"colour": "red", "ink": 14}),
                      ("move_window", {"x": 3, "y": 4}), ("resize_window", {"width": 50, "height": 12}),
                      ("focus_window", {}), ("lower_window", {}), ("raise_window", {}), ("describe", {})):
            say(c, d.ipc(c, id=f, **kv))
        say("move_many", d.ipc("move_many", moves=f"{f},5,6,44,11;{e},1,1;bad"))
        for t in ("verse", "gradient", "browser", "generative_lab", "contour_map", "paint", "life", "test_pattern"):
            d.ipc("create_window", type=t, x=4, y=2, w=70, h=22, gradient="radial")
        for v in ("ega", "dark_pastel", "monochrome"):
            say(f"set_theme_variant {v}", d.ipc("set_theme_variant", variant=v))
        ws = f"/tmp/{name}.json"
        say("export_state", d.ipc("export_state", path=ws))
        say("workspace", open(ws, encoding="latin-1").read())
        clear()
        say("import_state", d.ipc("import_state", path=ws))
        say("windows", json.dumps(windows()))
        say("cascade", d.ipc("cascade") + json.dumps(windows()))
        say("tile", d.ipc("tile") + json.dumps(windows()))
        clear()
        # A saved file with odd spacing, unknown keys, escapes and nested values.
        odd = ('{ "version" : 1 , "app":"x", "extra":{"a":[1,{"b":"}"}],"c":"\\"]"},\n "globals":{"patternMode":"tiled"},'
               '"windows":[ {"zz":[1,2,"]"],"id":"w1","type":"text_editor","title":"a \\"quoted\\" t","zoomed":false,'
               '"props":{"content":"line\\none\\ttab"},"bounds":{"w":40,"h":10,"x":3,"y":2}},'
               '{"type":"gradient","bounds":{"x":9,"y":4,"w":30,"h":12},"zoomed":true,"props":{"gradientType":"diagonal"}},'
               '{"type":"nothing","bounds":{"x":1,"y":1,"w":10,"h":5}},{"type":"verse"}]}')
        open(ws, "w").write(odd)
        say("open odd workspace", d.ipc("open_workspace", path=ws) + json.dumps(windows()))
        clear()
        for bad in ("{}", "", '{"version":1,"windows":[', "[]"):
            open(ws, "w").write(bad)
            say(f"open bad workspace {bad!r}", d.ipc("import_state", path=ws) + d.ipc("open_workspace", path=ws) + json.dumps(windows()))
        say("alive", str(d.alive()))
    finally:
        for left in desk:
            left.stop()
        for home in homes:
            shutil.rmtree(home, ignore_errors=True)
        open(out, "w").write("\n".join(lines) + "\n")
    print(f"{len(lines)} answers in {out}")


if __name__ == "__main__":
    main()
