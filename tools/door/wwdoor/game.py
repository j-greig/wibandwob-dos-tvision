"""Text games on a disk: a room graph held as data, played one command at a time, with a door out.

GAME.JSON:
    {"title": "...", "start": "room id", "moves": 60,
     "rooms": {"id": {"name": "...", "text": ["lines"], "art": ["lines"],
                      "exits": {"north": "id" | {"to": "id", "needs": "item", "locked": "text"}},
                      "items": ["item"], "end": false}},
     "prize": ["lines shown when an end room is reached"]}

Commands: look, go <exit> (or the exit word alone), take <item>, inv, leave. A game always ends: in an end room,
when the moves run out, or on leave. The same command five times running gets Scramble's comment instead of a turn.
"""
from __future__ import annotations

MAX_ROOMS, MAX_LINE, MAX_LINES = 64, 80, 30


def check_game(g: dict):
    from .disk import DiskError
    rooms = g.get("rooms")
    if not isinstance(rooms, dict) or not rooms or len(rooms) > MAX_ROOMS:
        raise DiskError(f"GAME.JSON needs 1 to {MAX_ROOMS} rooms")
    if g.get("start") not in rooms:
        raise DiskError("GAME.JSON start must name a room")
    if not any(r.get("end") for r in rooms.values()):
        raise DiskError("GAME.JSON needs at least one end room: every game has a door out")
    for rid, r in rooms.items():
        for key in ("text", "art"):
            lines = r.get(key, [])
            if not isinstance(lines, list) or len(lines) > MAX_LINES or any(
                    not isinstance(s, str) or len(s) > MAX_LINE for s in lines):
                raise DiskError(f"room {rid}: {key} is up to {MAX_LINES} lines of {MAX_LINE} characters")
        for ex, to in (r.get("exits") or {}).items():
            target = to.get("to") if isinstance(to, dict) else to
            if target not in rooms:
                raise DiskError(f"room {rid}: exit {ex} leads nowhere")


class Game:
    def __init__(self, data: dict):
        check_game(data)
        self.g = data
        self.room = data["start"]
        self.inv: list[str] = []
        self.taken: set = set()
        self.moves_left = int(data.get("moves", 60))
        self.over = False
        self.won = False
        self.last: list[str] = []

    def _room(self):
        return self.g["rooms"][self.room]

    def look(self) -> list[str]:
        r = self._room()
        items = [i for i in r.get("items", []) if (self.room, i) not in self.taken]
        out = [f"== {r.get('name', self.room)} =="] + r.get("art", []) + r.get("text", [])
        if items:
            out.append("You see: " + ", ".join(items) + ".")
        exits = list((r.get("exits") or {}).keys())
        out.append("Exits: " + (", ".join(exits) if exits else "none") + f".   Moves left: {self.moves_left}")
        return out

    def play(self, command: str) -> dict:
        cmd = " ".join(command.lower().split())[:60]
        if self.over:
            return {"lines": ["The game is over. The door is behind you."], "over": True, "won": self.won}
        self.last = (self.last + [cmd])[-5:]
        if len(self.last) == 5 and len(set(self.last)) == 1 and cmd not in ("look", "inv"):
            return {"lines": ["/ᐠ｡ﻌ｡ᐟ\\ you did that. it did not change. try another thing, or leave."],
                    "over": False, "won": False}
        words = cmd.split()
        verb = words[0] if words else "look"
        arg = " ".join(words[1:])
        r = self._room()
        exits = r.get("exits") or {}
        lines: list[str]
        if verb == "leave":
            self.over = True
            lines = ["You step out of the game. The fire is still going."]
        elif verb in ("look", "l"):
            lines = self.look()
        elif verb in ("inv", "inventory", "i"):
            lines = ["You carry: " + (", ".join(self.inv) if self.inv else "nothing") + "."]
        elif verb == "take":
            items = [i for i in r.get("items", []) if (self.room, i) not in self.taken]
            if arg in items:
                self.taken.add((self.room, arg))
                self.inv.append(arg)
                lines = [f"Taken: {arg}."]
            else:
                lines = [f"There is no {arg or 'thing'} here to take."]
            self._tick()
        else:
            if verb == "go":
                verb = arg
            if verb not in exits:
                lines = ["You can't go that way. " + ("Exits: " + ", ".join(exits) + "." if exits else "")]
            else:
                ex = exits[verb]
                to = ex.get("to") if isinstance(ex, dict) else ex
                need = ex.get("needs") if isinstance(ex, dict) else None
                if need and need not in self.inv:
                    lines = [ex.get("locked", f"It won't open. You need: {need}.")]
                else:
                    self.room = to
                    lines = self.look()
            self._tick()
        if not self.over and self._room().get("end"):
            self.over, self.won = True, True
            lines = lines + [""] + list(self.g.get("prize", ["You found the door out."]))
        if not self.over and self.moves_left <= 0:
            self.over = True
            lines = lines + ["", "The candle is out. A door you had not noticed opens onto the fire.",
                             "The game is over; you can sit by the fire or leave."]
        return {"lines": lines, "over": self.over, "won": self.won, "moves_left": self.moves_left}

    def _tick(self):
        self.moves_left -= 1
