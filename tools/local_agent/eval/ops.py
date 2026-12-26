"""Replay scripted ops (goals.jsonl `setup` and `oracle`) against the API. Used by run_eval (setup)
and test_checks (oracle). `ids` maps an alias to the window id the API returned.

primer {as, name, x, y[, w, h]} opens a primer by catalogue name through the open_primer registry
command at an explicit rect; w and h default to the catalogue's outer size."""
from __future__ import annotations

import json

import httpx


def run_ops(api: httpx.Client, ops: list[dict], ids: dict[str, str] | None = None) -> dict[str, str]:
    ids = {} if ids is None else ids
    for o in ops:
        k = o["op"]
        if k == "open":
            r = api.post("/windows", json=o["body"])
            r.raise_for_status()
            ids[o["as"]] = r.json()["id"]
        elif k == "text":
            api.post(f"/windows/{ids[o['win']]}/send_text",
                     json={"content": o["content"], "mode": o.get("mode", "append")}).raise_for_status()
        elif k == "figlet":
            api.post(f"/windows/{ids[o['win']]}/send_figlet",
                     json={"text": o["text"], "font": o.get("font", "standard")}).raise_for_status()
        elif k == "move":
            body = {c: o[c] for c in "xywh" if c in o}
            api.post(f"/windows/{ids[o['win']]}/move", json=body).raise_for_status()
        elif k in ("focus", "close"):
            api.post(f"/windows/{ids[o['win']]}/{k}", json={}).raise_for_status()
        elif k in ("tile", "cascade", "close_all"):
            api.post(f"/windows/{k}", json={}).raise_for_status()
        elif k == "primer":
            cat = {q["name"]: q for q in api.get("/primers/list").json().get("primers", [])}
            q = cat[o["name"]]
            rect = {"x": o.get("x", 0), "y": o.get("y", 0), "w": o.get("w", q["width"]), "h": o.get("h", q["height"])}
            r = api.post("/menu/command", json={"command": "open_primer", "args": {
                "path": q["path"], **{c: str(v) for c, v in rect.items()}, "want_id": "1"}})
            r.raise_for_status()
            ids[o["as"]] = json.loads(r.json()["result"])["id"]
        else:
            raise ValueError(f"unknown op {k}")
    return ids
