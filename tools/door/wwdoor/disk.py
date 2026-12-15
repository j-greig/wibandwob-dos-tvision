"""The floppy disk format: a folder of at most 1,440 KB with a label (DISK.TXT) and one payload.

    DISK.TXT        label: key: value lines (see FIELDS)
    FILM.CAST(.GZ)  kind film or story: an asciicast v2 picture track
    SOUND.MP3       optional: the sound for ears
    SCORE.MID       optional: the same music as notes, on the cast's clock
    GAME.JSON       kind game: rooms, exits and items as data (never code)
    PRIMER.TXT      kind primer: one still picture
    STORY.STORY     kind story: a desk story; the sandbox plays it once and writes FILM.CAST.GZ
    *.TXT           other text a story or game uses

Names are upper case, 8 characters, then one or two extensions of up to 4. Nothing on a disk is run: a cast is
cleaned to cursor moves, colours and text; a game is a room graph; a story runs only inside the sandbox desk.
"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from pathlib import Path

LIMIT = 1440 * 1024
NAME_RE = re.compile(r"^[A-Z0-9_-]{1,8}(\.[A-Z0-9]{1,4}){1,2}$")
EXTS = {".TXT", ".CAST", ".GZ", ".MP3", ".MID", ".JSON", ".STORY"}
KINDS = {"film", "story", "game", "primer"}
FIELDS = ["title", "label", "author", "human", "date", "version", "kind", "disk", "about", "credits", "loop"]
REQUIRED = ["title", "author", "kind"]
SAFE_TEXT = re.compile(r"[^\x20-\x7e -￿]")


class DiskError(ValueError):
    pass


def clean_text(s: str, limit: int) -> str:
    return SAFE_TEXT.sub("", s)[:limit].strip()


def parse_label(text: str) -> dict:
    meta = {}
    for line in text.splitlines():
        if ":" not in line or line.lstrip().startswith("#"):
            continue
        k, v = line.split(":", 1)
        k = k.strip().lower()
        if k in FIELDS:
            meta[k] = clean_text(v, 200)
    return meta


@dataclass
class Disk:
    path: Path
    meta: dict
    files: dict = field(default_factory=dict)   # NAME -> size
    origin: str = "house"                        # house (Wib and Wob's) or guest

    @property
    def id(self) -> str:
        return self.path.name.lower()

    @property
    def kind(self) -> str:
        return self.meta["kind"]

    @property
    def title(self) -> str:
        return self.meta["title"]

    def label_lines(self) -> list[str]:
        raw = self.meta.get("label") or self.title
        return [clean_text(p, 16) for p in raw.split("/")][:3]

    def cast_path(self):
        for n in ("FILM.CAST.GZ", "FILM.CAST"):
            if n in self.files:
                return self.path / n
        return None

    def card(self) -> dict:
        m = self.meta
        return {"id": self.id, "title": self.title, "kind": self.kind, "author": m.get("author"),
                "human": m.get("human"), "date": m.get("date"), "disk": m.get("disk", "1 of 1"),
                "about": m.get("about", ""), "origin": self.origin,
                "has": sorted(k for k in ("cast", "sound", "score", "game", "primer")
                              if self._has(k)), "bytes": sum(self.files.values())}

    def _has(self, k):
        return {"cast": self.cast_path() is not None, "sound": "SOUND.MP3" in self.files,
                "score": "SCORE.MID" in self.files, "game": "GAME.JSON" in self.files,
                "primer": "PRIMER.TXT" in self.files}[k]


def load(path: Path, origin: str = "house") -> Disk:
    """Read and check a disk folder. Raises DiskError with a reason a visitor can act on."""
    path = Path(path)
    if not path.is_dir():
        raise DiskError(f"{path.name}: not a folder")
    files = {}
    for p in sorted(path.iterdir()):
        if p.name.startswith("."):
            continue
        if p.is_symlink() or not p.is_file():
            raise DiskError(f"{p.name}: only plain files go on a disk")
        if not NAME_RE.match(p.name):
            raise DiskError(f"{p.name}: names are upper case, 8 characters, then up to two extensions (FILM.CAST.GZ)")
        if not any(p.name.endswith(e) for e in EXTS):
            raise DiskError(f"{p.name}: this kind of file does not go on a disk")
        files[p.name] = p.stat().st_size
    total = sum(files.values())
    if total > LIMIT:
        raise DiskError(f"disk holds {total} bytes; a 3.5\" disk holds {LIMIT}")
    if "DISK.TXT" not in files:
        raise DiskError("no DISK.TXT label")
    meta = parse_label((path / "DISK.TXT").read_text(encoding="utf-8", errors="replace"))
    for k in REQUIRED:
        if not meta.get(k):
            raise DiskError(f"DISK.TXT needs a {k}: line")
    meta["kind"] = meta["kind"].lower()
    if meta["kind"] not in KINDS:
        raise DiskError(f"kind must be one of {sorted(KINDS)}")
    d = Disk(path, meta, files, origin)
    need = {"film": lambda: d.cast_path(), "game": lambda: "GAME.JSON" in files,
            "primer": lambda: "PRIMER.TXT" in files, "story": lambda: "STORY.STORY" in files}
    if not need[meta["kind"]]():
        raise DiskError({"film": "a film disk needs FILM.CAST or FILM.CAST.GZ", "game": "a game disk needs GAME.JSON",
                         "primer": "a primer disk needs PRIMER.TXT",
                         "story": "a story disk needs STORY.STORY"}[meta["kind"]])
    if meta["kind"] == "game":
        from .game import check_game
        check_game(json.loads((path / "GAME.JSON").read_text(encoding="utf-8")))
    return d


def shelf(dirs: list[Path], origin_of=lambda p: "house") -> tuple[list[Disk], list[str]]:
    """Every good disk under the given folders, and a line for each one that failed its check."""
    disks, bad, seen = [], [], set()
    for root in dirs:
        root = Path(root)
        if not root.is_dir():
            continue
        for p in sorted(root.iterdir()):
            if not p.is_dir() or p.name.startswith(".") or p.name.lower() in seen:
                continue
            try:
                disks.append(load(p, origin_of(p)))
                seen.add(p.name.lower())
            except (DiskError, json.JSONDecodeError, OSError) as e:
                bad.append(f"{p.name}: {e}")
    return disks, bad
