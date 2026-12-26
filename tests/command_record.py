#!/usr/bin/env python3
"""Writes down how a desktop answers good and bad parameters, so two builds can be compared with diff.

    python3 tests/command_record.py build/app/wwdos /tmp/after.txt [name]

tests/desk_record.py calls every command once or twice; this one takes the commands that read
parameters and sends each of them complete, with each parameter left out, empty and nonsense in turn,
by both doors of the socket (its own name, and exec_command). After a call that changed the windows it
writes the windows too, and at the end the act log, which holds the parameters as the socket kept them.
"""
import fcntl
import json
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "resident"))
from resident_lib import Desk  # noqa: E402

PRIMERS = "modules/example-primers/primers/"
BOX = {"x": 5, "y": 3, "w": 44, "h": 12}
XY2 = {"x0": 1, "y0": 2, "x1": 9, "y1": 5}

# Builds from before app/command_params.h end the app on a number that is not one here;
# tests/resident/test_command_table.py covers it.
NO_NONSENSE = {("exec", "move_window"), ("exec", "resize_window"), ("exec", "desktop_color"), ("own", "desktop_color")}


def specs(ed, paint, fig, lab, tmp):
    primer = sorted(os.listdir(PRIMERS))[0]
    return [
        # the desktop
        ("pattern_mode", {"mode": "tiled"}), ("pattern_mode", {"mode": "continuous"}),
        ("set_theme_mode", {"mode": "dark"}), ("set_theme_variant", {"variant": "ega", "sweep_ms": 0}),
        ("reset_theme", {}), ("desktop_preset", {"preset": "noir"}), ("desktop_texture", {"char": "."}),
        ("desktop_color", {"fg": 3, "bg": 1}),
        ("chrome_set", {"part": "menu", "text": "hello"}), ("chrome_set", {"part": "reset", "text": ""}),
        ("pan", {"dx": 4, "dy": 2}), ("pan_to", {"x": 6, "y": 1}), ("pan_home", {}), ("pan_state", {}),
        ("sprite", {"name": "s", "text": "o", "x": 3, "y": 3}), ("sprite_state", {}), ("sprite_clear", {"name": "s"}),
        ("inject_command", {"cmd_id": 9999}), ("desk_record", {"action": "state", "file": tmp + ".cast", "fps": 5}),
        ("import_state", {"path": "/tmp/no-such-workspace.json"}),
        ("export_state", {"path": "/no/such/dir/x.json"}),
        # windows by id
        ("move_window", {"id": ed, "x": 6, "y": 5}), ("resize_window", {"id": ed, "width": 50, "height": 14}),
        ("resize_window", {"id": ed, "w": 48, "h": 13}), ("move_many", {"moves": f"{ed},4,4,40,12;{fig},9,9;x;{ed},1"}),
        ("window_shadow", {"id": ed, "on": "true"}), ("window_shadow", {"id": ed, "on": "1"}),
        ("window_title", {"id": ed, "title": "a b"}), ("window_colour", {"id": ed, "colour": "red", "ink": 14}),
        ("scroll_window", {"id": ed, "to": 2, "by": 1}), ("focus_window", {"id": ed}), ("raise_window", {"id": fig}),
        ("lower_window", {"id": ed}), ("window_text", {"id": ed}),
        ("send_text", {"id": ed, "content": "one", "mode": "replace", "position": "end"}),
        ("send_text", {"id": ed, "content": "base64:dHdv", "mode": "append"}),
        ("send_figlet", {"id": ed, "text": "hi", "font": "small", "width": 40, "mode": "append"}),
        ("gen_lab", {"id": lab, "action": "nonsense"}),
        # paint
        ("paint_cell", {"id": paint, "x": 1, "y": 1, "fg": 4, "bg": 2}), ("paint_cell", {"id": paint, "x": 999, "y": -5}),
        ("paint_text", {"id": paint, "x": 2, "y": 2, "text": "wib", "fg": 12, "bg": 1}),
        ("paint_text", {"id": paint, "x": -2, "y": 0, "text": "wobble"}),
        ("paint_line", {"id": paint, **XY2, "erase": 0}), ("paint_line", {"id": paint, **XY2, "erase": 1}),
        ("paint_line", {"id": paint, "x0": -9, "y0": -9, "x1": 400, "y1": 90}),
        ("paint_rect", {"id": paint, **XY2, "erase": "true"}), ("paint_rect", {"id": paint, **XY2, "erase": 1}),
        ("paint_grid", {"id": paint, "x": 1, "y": 6, "w": 3, "h": 1, "chars": "YWJj", "attrs": "base64:AQID"}),
        ("paint_stamp_figlet", {"id": paint, "text": "o", "font": "small", "x": 3, "y": 3, "fg": 9, "bg": 1}),
        ("paint_export", {"id": paint, "path": tmp + ".txt"}), ("paint_save", {"id": paint, "path": tmp + ".wwp"}),
        ("paint_load", {"id": paint, "path": tmp + ".wwp"}), ("open_paint_file", {"path": tmp + ".wwp"}),
        ("paint_clear", {"id": paint}), ("paint_bare", {"id": paint, "on": "1"}), ("paint_bare", {"id": paint, "on": "0"}),
        # figlet
        ("figlet_set_text", {"id": fig, "text": "wob"}), ("figlet_set_font", {"id": fig, "font": "slant"}),
        ("figlet_set_color", {"id": fig, "fg": "#ff0000", "bg": "#000010"}),
        ("preview_figlet", {"text": "ab cd", "font": "small", "width": 12, "info": "true"}),
        # what opens a window
        ("open_primer", {"path": primer, **BOX, "title": "p", "frameless": "1", "shadowless": "true",
                         "colour": "blue", "ink": 3, "want_id": 1}),
        ("open_primer", {"path": PRIMERS + primer, "colour": "no-colour"}),
        ("open_primer", {"path": "/tmp/nothing-here.txt"}),
        ("open_figlet_text", {"text": "hey", "font": "small", "x": 4, "y": 4, "shadow": "false"}),
        ("open_text_editor", {"title": "t"}), ("open_gradient", {"kind": "radial"}), ("open_verse", {**BOX}),
        ("open_contour_map", {}), ("open_hill", {"path": "/tmp/nothing-here.txt"}), ("open_apps", {}),
        ("open_feed", {**BOX, "by": "person"}), ("open_tr808", {**BOX, "preset": "x", "audio": 0}), ("new_paint_canvas", {}),
        ("open_room_chat", {}), ("open_browser", {}), ("open_wibwob", {}), ("open_gallery", {}),
        ("open_terminal", {**BOX, "exec": "true", "title": "t", "hold": 1}), ("open_terminal", {}),
        ("open_rex", {"session": "s", "fit": 1, **BOX, "title": "rex"}),
        ("terminal_write", {"text": "x", "window_id": "w9999"}), ("terminal_read", {"window_id": "w9999"}),
        ("open_synth", {**BOX, "audio": 0}), ("open_cast", {"file": "/tmp/no.cast"}), ("cast_state", {"id": "w9"}),
        ("tr808", {"action": "state", "id": "w9999"}), ("gallery_list", {"tab": "1"}),
        ("gallery_list", {"tab": "6", "search": "cat"}),
        ("create_window", {"type": "verse", **BOX, "colour": "red", "ink": 4}),
        ("create_window", {"type": "verse", "colour": "no-colour"}), ("create_window", {"type": "boot"}),
        ("create_window", {"type": "vers"}), ("create_window", {"type": "text_editor", "title": "q"}),
        ("create_window", {"type": "gradient", "gradient": "radial"}),
        ("create_window", {"type": "frame_player", "path": PRIMERS + primer, "frameless": "true", "shadowless": 1, "title": "f"}),
        ("create_window", {"type": "text_view", "path": PRIMERS + primer}),
        ("create_window", {"type": "figlet_text", "text": "z", "font": "small", "frameless": 1, "shadowless": "true"}),
        ("create_window", {"type": "hill", "path": "/tmp/nothing-here.txt"}),
        ("create_window", {"type": "feed", "by": "wib"}), ("create_window", {"type": "tracker", "track": "none-such"}),
        ("create_window", {"type": "event_score", "score": "none-such"}), ("create_window", {"type": "tr808", "tempo": 90, "audio": 0}),
        # talk: only what stops before a model or a network
        ("room_chat_receive", {"sender": "a", "text": "hi", "ts": "1700000000"}),
        ("room_presence", {"participants": '[{"id":"a","name":"b"}]'}), ("room_chat_pending", {}), ("room_chat_display_name", {}),
        ("chat_receive", {"sender": "a", "text": "hi"}), ("get_chat_history", {}),
        ("wibwob_ask", {"text": ""}), ("scramble_say", {"text": ""}), ("browser_fetch", {}),
        # the residents' door
        ("help", {"name": "tile"}), ("help", {}), ("describe", {"id": ed, "limit": 2}), ("look_mark", {"on": 1}),
        ("look_read", {"id": ed, "from": 1, "limit": 2}), ("look_study", {"x": 1, "y": 1, "w": 5, "h": 1}),
        ("window_owner", {"id": ed, "owner": "wib"}), ("resident_hand", {"on": 1}), ("resident_manners", {"share_ms": 5}),
        ("resident_mode", {"mode": "flow"}), ("resident_undo", {"list": 1}), ("resident_listen", {}),
        ("room_say", {"text": "hello", "to": "wob"}), ("tool_read", {"name": "none"}), ("get_logbook", {"limit": 1}),
        ("film_seek", {"id": "w9"}), ("door_list", {}), ("panel", {}), ("rex_world", {}), ("standing", {}), ("tool_list", {}),
        ("mosh_nonsense", {"value": 1}), ("mosh_amount", {"value": 30}), ("look_nonsense", {}), ("resident_nonsense", {}),
        ("open_nonsense", {}), ("tiel", {}), ("get_capabilities", {}), ("get_window_types", {}), ("get_state", {}),
        ("get_canvas_size", {}), ("ping", {}), ("subscribe", {}),
    ]


MASK = [(r'"(\w*ms|t|at|n|ts|now|seq|since|last|clock\w*|frames|bytes|pid|us|last_us|max_us|uptime_s|ticks)":-?[\d.]+', r'"\1":0'),
        (r"\d{4}-\d\d-\d\d[T ]\d\d:\d\d(:\d\d)?(\.\d+)?Z?", "<time>"), (r"\b\d\d:\d\d(:\d\d)?\b", "<clock>"),
        (r'generative lab, preset[^"]*', "generative lab")]


def main():
    binary, out = sys.argv[1], sys.argv[2]
    name = sys.argv[3] if len(sys.argv) > 3 else f"command{os.getpid()}"
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    tmp = f"/tmp/cr{os.getpid()}"   # short: the act log cuts a value at 24 characters
    turn = open("/tmp/wwdos-command-record.lock", "w")      # some commands write in the checkout: two recorders take turns
    fcntl.flock(turn, fcntl.LOCK_EX)
    had_state, had_exports = os.path.exists("workspace_state.json"), os.path.exists("exports")
    lines = []

    def say(what, answer):
        for pattern, instead in MASK:
            answer = re.sub(pattern, instead, answer)
        lines.append(f"## {what}\n{answer}".replace(tmp, "<tmp>").replace(tmp[5:], "<tmp>").replace(name, "<name>"))

    path = ":".join(p for p in os.environ["PATH"].split(":") if not os.path.exists(os.path.join(p, "claude")))
    d = Desk(name, binary, env={"PATH": path, "WWDOS_SOUND_OUT": "null"})
    shutil.rmtree(d.home, ignore_errors=True)   # window ids carry on from the last waking

    def sweep():
        for end in (".txt", ".wwp", ".zz9", ".json", ".cast"):
            if os.path.exists(tmp + end) and os.path.abspath(tmp + end) != os.path.abspath(out):
                os.remove(tmp + end)
    sweep()
    d.start()
    try:
        def new(kind, **kv):
            return json.loads(d.ipc("create_window", type=kind, **kv))["id"]
        ed = new("text_editor", x=2, y=2, w=50, h=14, title="notes")
        paint = new("paint", x=30, y=4, w=60, h=24)
        fig = new("figlet_text", text="wib", font="small", x=20, y=8, w=40, h=10)
        lab = new("generative_lab", x=60, y=8, w=60, h=24)
        keep = {ed, paint, fig, lab}

        def windows():
            return [[w.get(k) for k in ("id", "type", "title", "x", "y", "w", "h", "focused")] for w in d.state()["windows"]]

        seen = windows()

        def call(door, cmd, kv, what):
            nonlocal seen
            answer = d.ipc(cmd, **kv) if door == "own" else d.ipc("exec_command", name=cmd, **{k: v for k, v in kv.items() if k != "name"})
            say(f"{door} {cmd} {what} {json.dumps(kv)}", answer)
            now = windows()
            if now != seen:
                say("  windows", json.dumps(now))
            for w in now:
                if w[0] not in keep:
                    d.ipc("close_window", id=w[0])
            seen = windows()

        for cmd, kv in specs(ed, paint, fig, lab, tmp):
            for door in ("own", "exec"):
                call(door, cmd, kv, "whole")
                for k in kv:
                    if k == "name" and door == "exec":
                        continue
                    call(door, cmd, {a: b for a, b in kv.items() if a != k}, f"without {k}")
                    call(door, cmd, {**kv, k: ""} if (door, cmd) not in NO_NONSENSE or k == "id" else kv, f"empty {k}")
                    if (door, cmd) not in NO_NONSENSE and cmd not in ("chrome_set",):
                        call(door, cmd, {**kv, k: tmp + ".zz9" if k == "path" else "zz9"}, f"nonsense {k}")
            if cmd.startswith("paint_"):
                say("  picture", d.ipc("exec_command", name="paint_export", id=paint))
        say("exec_command without a name", d.ipc("exec_command"))
        say("exec_command empty name", d.ipc("exec_command", name=""))
        batch = "cmd:tile\ncmd:batch lines=x\n\ncmd:subscribe_events\ncmd:move_window id=w9 x=1\ncmd:nothing\ncmd:exec_command name=paint_clear\n"
        say("batch", d.ipc("batch", lines=batch))
        import base64
        say("batch base64", d.ipc("batch", lines="base64:" + base64.b64encode(batch.encode()).decode()))
        say("batch of nothing", d.ipc("batch"))
        # A resident held back by the Laws of Jam, by both doors and in a batch.
        who = {"actor": "wob", "source": "resident"}
        say("witness", d.ipc("resident_mode", mode="witness", **who))
        for door, kv in (("tile", {}), ("exec_command", {"name": "tile"}), ("create_window", {"type": "verse"}), ("get_state", {}),
                         ("exec_command", {"name": "desktop_get"}), ("batch", {"lines": "cmd:tile"})):
            answer = d.ipc(door, **kv, **who)
            say(f"witness {door} {kv}", answer if door != "get_state" else str(len(answer) > 100))
        say("flow", d.ipc("resident_mode", mode="flow", **who))
        say("claims the console", d.ipc("tile", source="console"))
        # A file that cannot be read opens a dialog, which holds the answer: only a good one and no path here.
        with open(tmp + ".json", "w") as f:
            f.write('{"version":1,"windows":[{"type":"verse","bounds":{"x":3,"y":2,"w":40,"h":12}}]}')
        for door, kv in (("open_workspace", {}), ("exec_command", {"name": "open_workspace"})):
            say(f"{door} without path", d.ipc(door, **kv))
            say(f"{door} empty path", d.ipc(door, path="", **kv))
            say(f"{door} good path", d.ipc(door, path=tmp + ".json", **kv) + json.dumps(windows()))
        say("acts", d.ipc("acts", limit=2000).replace("},{", "},\n{"))
        # The windows follow the desktop's new size a moment later, so this one comes after the act log.
        for on in ("true", "0", "zz9", "1", "", "false", None):
            for door, kv in (("desktop_gallery", {}), ("exec_command", {"name": "desktop_gallery"})):
                say(f"{door} on={on}", d.ipc(door, **kv, **({} if on is None else {"on": on})))
        say("alive", str(d.alive()))
    finally:
        d.stop()
        if not had_state and os.path.exists("workspace_state.json"):   # export_state without a path writes it here
            os.remove("workspace_state.json")
        if not had_exports:   # the generative lab's snapshots
            shutil.rmtree("exports", ignore_errors=True)
        sweep()
        open(out, "w").write("\n".join(lines) + "\n")
    print(f"{len(lines)} answers in {out}")


if __name__ == "__main__":
    main()
