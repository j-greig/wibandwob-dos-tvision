"""Artwork catalogue for the `picture` statement: the Wib&Wob primers plus Joan G. Stark's (jgs) ASCII art.

    python3 tools/local_agent/nano/art.py js tools/local_agent/nano/web/art.js   # write window.NANO_ART for the pages
    python3 tools/local_agent/nano/art.py pick cat skull any transfer            # show what each word picks

Each piece has words (name, title, tags). `pick(words, used)` scores pieces by shared words, tries synonyms
(SYN: block words such as transfer, swap, mint, USDT) when nothing matches, and skips pieces already on the desk.
"any" picks a piece at random. Primers open as primer windows on the desktop; jgs pieces open as text
windows that keep the artist's `jgs` signature and are titled with the piece's name.

jgs source: github.com/j-greig/jgs, a fork of github.com/oldcompcz/jgs (a copy of Joan Stark's GeoCities
gallery). The upstream repo carries no licence file; credit travels with each piece (the jgs mark in the art,
the title, the source page).
"""
from __future__ import annotations

import json
import random
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
PRIMERS = REPO / "modules/wibwob-2026/primers"
PRIMER_TAGS = REPO / "modules/wibwob-2026/primer-tags.json"
JGS = Path.home() / "Repos/symbient-skills/skills/joan-stark-ascii-art"
LARDER = Path.home() / "Repos/wibandwob/studio/larder/primers"   # described house primers (tldr, tags, class)
MAX_W, MAX_H = 64, 24          # jgs pieces larger than this stay out (desk windows are about 60x16)
PRIMER_MAX_W, PRIMER_MAX_H = 90, 32

# Words from a request or an Ethereum block -> words the catalogue holds. Tried only when a word matches nothing.
SYN = {
    "transfer": ["letter", "mail", "envelope"], "transfers": ["letter", "mail"], "send": ["mail", "letter"],
    "swap": ["fish", "trade", "arrow"], "exchange": ["trade", "scale"], "trade": ["ship", "scale"],
    "approve": ["owl", "check", "judge"], "approval": ["owl", "judge"], "permit": ["key", "door"],
    "mint": ["coin", "money", "factory", "tree"], "burn": ["fire", "candle", "dragon"], "fee": ["coin", "till"],
    "deposit": ["bank", "piggy", "money", "till"], "withdraw": ["money", "bag", "till"], "claim": ["treasure", "chest"],
    "stake": ["anchor", "steak"], "unstake": ["anchor"], "lock": ["key", "castle"], "unlock": ["key", "door"],
    "bridge": ["bridge", "boat", "ship"], "multicall": ["telephone", "phone"], "call": ["telephone", "phone"],
    "execute": ["robot", "computer"], "transmit": ["radio", "antenna", "telephone"],
    "handle": ["hand"], "sell": ["money", "shop"], "order": ["shop", "box"], "receive": ["mail", "letter"], "exec": ["robot", "computer"], "fallback": ["parachute", "umbrella"],
    "liquidate": ["shark", "skull"], "liquidation": ["shark", "skull"], "borrow": ["hand", "bag"],
    "repay": ["money", "hand"], "flash": ["lightning", "rabbit"], "flashloan": ["lightning", "rabbit"],
    "vote": ["owl", "castle"], "delegate": ["dog", "hand"], "governance": ["castle", "crown", "king"],
    "safe": ["safe", "castle", "key"], "multisig": ["key", "castle"], "wallet": ["bag", "money"],
    "nft": ["picture", "frame", "cat"], "erc721": ["picture", "frame"], "erc1155": ["picture", "box"],
    "erc20": ["coin", "money"], "token": ["coin", "money"], "tokens": ["coin", "money"],
    "eth": ["diamond", "crystal"], "weth": ["diamond", "box"], "ether": ["diamond", "crystal"],
    "usdt": ["dollar", "money"], "usdc": ["dollar", "money"], "dai": ["dollar", "money"], "usd": ["dollar", "money"],
    "uniswap": ["unicorn", "horse"], "uni": ["unicorn"], "pepe": ["frog"], "shib": ["dog"], "doge": ["dog"],
    "aave": ["ghost"], "link": ["chain", "anchor"], "chainlink": ["chain"], "lido": ["swan", "sea"],
    "steth": ["swan", "sea"], "curve": ["snake", "wave"], "maker": ["robot", "factory"], "comp": ["clock"],
    "gas": ["fire", "candle", "kettle"], "block": ["castle", "box", "brick"], "builder": ["castle", "robot"],
    "miner": ["mine", "shovel"], "validator": ["judge", "owl"], "withdrawal": ["bag", "money"],
    "contract": ["scroll", "book"], "deploy": ["rocket", "ship"], "create": ["egg", "baby"], "create2": ["egg"],
    "router": ["map", "compass"], "pool": ["pool", "fish", "sea"], "vault": ["safe", "castle"],
    "oracle": ["owl", "crystal"], "airdrop": ["parachute", "balloon"], "rug": ["rug", "carpet"],
    "whale": ["whale", "fish"], "bot": ["robot"], "mev": ["shark", "robot"], "sandwich": ["sandwich", "bread"],
    "arbitrage": ["shark", "fish"], "relay": ["runner", "horse"], "proxy": ["mask", "puppet"],
    "upgrade": ["butterfly", "rocket"], "pause": ["clock", "cat"], "owner": ["king", "crown"],
    "admin": ["king", "crown"], "signature": ["pen", "quill"], "sign": ["pen", "quill"], "hash": ["spider", "web"],
    "nonce": ["dice", "clock"], "random": ["dice"], "timestamp": ["clock"], "time": ["clock", "hourglass"],
    "empty": ["ghost", "moon"], "zero": ["ghost", "egg"], "big": ["whale", "elephant"], "small": ["mouse", "ant"],
    "many": ["ant", "bee", "fish"], "fail": ["skull", "bomb"], "failed": ["skull", "bomb"], "revert": ["skull", "snail"],
    "success": ["trophy", "star"], "gold": ["treasure", "crown"], "money": ["money", "bag", "piggy"],
    "picture": ["frame", "cat"], "pictures": ["frame", "cat"], "art": ["frame", "angel"],
    "kitten": ["cat"], "kitty": ["cat"], "puppy": ["dog"], "doggo": ["dog"], "bunny": ["rabbit"],
    "creature": ["being"], "monster": ["being", "dragon"], "robots": ["robot"], "home": ["house", "castle"],
}
STOP = {"a", "an", "the", "of", "and", "to", "in", "on", "with", "for", "ii", "iii", "iv", "jgs", "joan", "stark",
        "art", "ascii", "small", "big", "large", "little", "one", "two", "www", "anim", "nbsp", "s"}


def words_of(s: str) -> list[str]:
    out = []
    for w in re.findall(r"[a-z0-9]+", s.lower().replace("&nbsp;", " ")):
        if w in STOP or len(w) < 2:
            continue
        out.append(w)
        if len(w) > 3 and w.endswith("s") and not w.endswith("ss"):
            out.append(w[:-1])
    return out


def _first_frame(text: str) -> str:
    lines = text.split("\n")
    if "----" in [ln.rstrip() for ln in lines]:
        lines = lines[:[ln.rstrip() for ln in lines].index("----")]
    while lines and not lines[-1].strip():
        lines.pop()
    while lines and not lines[0].strip():
        lines.pop(0)
    return "\n".join(ln.rstrip() for ln in lines)


def _larder_primers() -> list[dict]:
    """House primers from the larder (credit "Wib&Wob house primer"): {id, words, art}. Words from id, tldr, tags, class."""
    out = []
    for f in sorted(LARDER.glob("_*/*.md")) if LARDER.exists() else []:
        t = f.read_text(errors="replace")
        m = re.match(r"---\n(.*?)\n---\n", t, re.S)
        g = re.search(r"```grid\n(.*?)\n```", t, re.S)
        if not m or not g or "credit: Wib&Wob house primer" not in m.group(1):
            continue
        head = m.group(1)
        rid = re.search(r"^id: (.+)$", head, re.M).group(1).strip()
        tldr = (re.search(r"^tldr: (.+)$", head, re.M) or [None, ""])[1]
        tags = re.findall(r"^- (.+)$", head.split("\ntags:", 1)[-1].split("\nvisibility:", 1)[0], re.M)
        cls = (re.search(r"^class: (.+)$", head, re.M) or [None, ""])[1]
        ws = words_of(rid) + [w for x in tags for w in words_of(x)] + words_of(cls) + words_of(tldr)
        art = g.group(1).rstrip()
        if art.strip():
            out.append({"id": rid, "words": [w for w in dict.fromkeys(ws) if w not in STOP], "art": art})
    return out


def catalogue(with_art: bool = True) -> list[dict]:
    """Every piece: {id, kind, name, title, words, w, h, art?, src?}. Primers first."""
    tags = json.loads(PRIMER_TAGS.read_text()) if PRIMER_TAGS.exists() else {}
    out = []
    for f in sorted(PRIMERS.glob("*.txt")):
        art = _first_frame(f.read_text(errors="replace"))
        lines = art.split("\n")
        w, h = max((len(ln) for ln in lines), default=1), len(lines)
        if w > PRIMER_MAX_W or h > PRIMER_MAX_H:
            continue
        t = tags.get(f.stem, {})
        ws = list(dict.fromkeys(words_of(f.stem) + [x for tg in t.get("tags", []) for x in words_of(tg)]))
        e = {"id": f.stem, "kind": "primer", "name": f.stem, "title": f.stem, "words": ws, "w": w, "h": h, "app": True}
        if with_art:
            e["art"] = art
        out.append(e)
    by_id = {e["id"]: e for e in out}
    for rec in _larder_primers():
        e = by_id.get(rec["id"])
        if e:  # the app has it: add the larder's description words
            e["words"] = list(dict.fromkeys(e["words"] + rec["words"]))
            continue
        art, lines = rec["art"], rec["art"].split("\n")
        w, h = max((len(ln) for ln in lines), default=1), len(lines)
        if w > PRIMER_MAX_W or h > PRIMER_MAX_H:
            continue
        e = {"id": rec["id"], "kind": "primer", "name": rec["id"], "title": rec["id"], "words": rec["words"], "w": w, "h": h}
        if with_art:
            e["art"] = art
        out.append(e)
    idx = JGS / "INDEX.json"
    if not idx.exists():
        return out
    seen = set()
    for x in json.loads(idx.read_text())["entries"]:
        if x["width"] > MAX_W or x["height"] > MAX_H or x["charset"] != "ascii-7bit":
            continue
        title = re.sub(r"&\w+;", " ", x["title"]).strip(" -")
        if not re.fullmatch(r"[A-Za-z][A-Za-z '\-]{1,30}", title):
            continue
        ws = list(dict.fromkeys(words_of(title) + [w for tg in x["tags"] for w in words_of(tg)] + words_of(x.get("category") or "")))
        if not ws:
            continue
        path = JGS / "examples" / x["filename"]
        if not path.exists():
            continue
        body = path.read_text(errors="replace").split("\n")
        while body and body[0].startswith("# "):
            body.pop(0)
        art = _first_frame("\n".join(body))
        if not art or art in seen:
            continue
        seen.add(art)
        lines = art.split("\n")
        e = {"id": "jgs-" + x["filename"].rsplit(".", 1)[0], "kind": "jgs", "name": x["filename"].rsplit(".", 1)[0],
             "title": title.title(), "words": ws, "w": max(len(ln) for ln in lines), "h": len(lines),
             "src": x["source"]}
        if with_art:
            e["art"] = art
        out.append(e)
    return out


class Picker:
    """Same scoring as pick() in web/pictures.js."""

    def __init__(self, cat: list[dict], seed: int | None = None):
        self.cat = cat
        self.rng = random.Random(seed)
        self.by_name = {e["name"]: e for e in cat}
        self.index: dict[str, list[int]] = {}
        for i, e in enumerate(cat):
            for w in e["words"]:
                self.index.setdefault(w, []).append(i)

    def _scores(self, ws: list[str]) -> dict[int, float]:
        sc: dict[int, float] = {}
        for k, w in enumerate(ws):
            for i in self.index.get(w, []):
                e = self.cat[i]
                pos = e["words"].index(w)
                sc[i] = sc.get(i, 0) + 3.0 / (1 + pos) + 1 + (0.5 if k == 0 else 0)
        return sc

    def pick(self, text: str, used: set[str] = frozenset()) -> dict:
        name = text.strip().lower().replace(" - ", "-").replace(" ", "-")
        if name in self.by_name and name not in used:
            return self.by_name[name]
        ws = words_of(text)
        free = [e for e in self.cat if e["id"] not in used] or self.cat
        if not ws or ws == ["any"] or "any" in ws and len(ws) == 1:
            return self.rng.choice(free)
        sc = self._scores([w for w in ws if w != "any"])
        if not sc:
            sc = self._scores([s for w in ws for s in SYN.get(w, [])])
        ranked = sorted((i for i in sc if self.cat[i]["id"] not in used), key=lambda i: (-sc[i], i))
        if not ranked:
            ranked = sorted(sc, key=lambda i: (-sc[i], i))
        if not ranked:
            return self.rng.choice(free)
        top = [i for i in ranked if sc[i] >= sc[ranked[0]] - 0.01][:6]
        return self.cat[self.rng.choice(top)]


def write_js(path: Path) -> None:
    cat = catalogue()
    keep = ["id", "kind", "name", "title", "words", "w", "h", "art"]
    data = {"syn": SYN, "stop": sorted(STOP), "pieces": [{k: e[k] for k in keep} for e in cat]}
    path.write_text("window.NANO_ART = " + json.dumps(data, separators=(",", ":"), ensure_ascii=False) + ";\n")
    print(f"{path} {path.stat().st_size} bytes, {len(cat)} pieces "
          f"({sum(e['kind'] == 'primer' for e in cat)} primers)")


if __name__ == "__main__":
    import sys
    a = sys.argv[1:]
    if a[:1] == ["js"]:
        write_js(Path(a[1]))
    elif a[:1] == ["pick"]:
        p = Picker(catalogue(with_art=False), seed=1)
        for w in a[1:]:
            e = p.pick(w)
            print(f"{w:12} -> {e['kind']:6} {e['title']}")
    else:
        print(__doc__)
