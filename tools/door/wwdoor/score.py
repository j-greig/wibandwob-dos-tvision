"""Music as text: read a standard MIDI file and write it as tracker rows an agent can read while it watches.

A disk's sound comes in three forms on one clock: SOUND.MP3 for ears, SCORE.MID for synths, and the rows made
here for readers. Only note on/off and tempo are read; everything else in the file is skipped.
"""
from __future__ import annotations

import struct
from pathlib import Path

NAMES = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]


def note_name(n: int) -> str:
    return f"{NAMES[n % 12]}{n // 12 - 1}"


def _varlen(b: bytes, i: int):
    v = 0
    while True:
        c = b[i]
        i += 1
        v = (v << 7) | (c & 0x7F)
        if not c & 0x80:
            return v, i


def read_midi(path: Path) -> list[tuple[float, float, int, int]]:
    """Notes as (start s, end s, midi number, velocity), sorted by start."""
    b = Path(path).read_bytes()
    if b[:4] != b"MThd":
        raise ValueError("not a MIDI file")
    hlen = struct.unpack(">I", b[4:8])[0]
    _fmt, ntrk, div = struct.unpack(">HHH", b[8:14])
    if div & 0x8000:
        raise ValueError("SMPTE time division is not supported")
    i = 8 + hlen
    raw = []          # (tick, kind, a, b) kind: 'on','off','tempo'
    for _ in range(ntrk):
        if b[i:i + 4] != b"MTrk":
            break
        tlen = struct.unpack(">I", b[i + 4:i + 8])[0]
        j, end, tick, status = i + 8, i + 8 + tlen, 0, 0
        while j < end:
            dt, j = _varlen(b, j)
            tick += dt
            c = b[j]
            if c == 0xFF:
                typ, ln = b[j + 1], None
                ln, k = _varlen(b, j + 2)
                if typ == 0x51 and ln == 3:
                    raw.append((tick, "tempo", int.from_bytes(b[k:k + 3], "big"), 0))
                j = k + ln
                continue
            if c in (0xF0, 0xF7):
                ln, k = _varlen(b, j + 1)
                j = k + ln
                continue
            if c & 0x80:
                status = c
                j += 1
            hi = status & 0xF0
            if hi in (0x80, 0x90, 0xA0, 0xB0, 0xE0):
                d1, d2 = b[j], b[j + 1]
                j += 2
                if hi == 0x90 and d2 > 0:
                    raw.append((tick, "on", d1, d2))
                elif hi == 0x80 or (hi == 0x90 and d2 == 0):
                    raw.append((tick, "off", d1, 0))
            else:
                j += 1
        i = end
    raw.sort(key=lambda r: (r[0], 0 if r[1] == "tempo" else 1))
    tempo, last_tick, secs = 500000, 0, 0.0
    open_notes: dict[int, list] = {}
    notes = []
    for tick, kind, a, v in raw:
        secs += (tick - last_tick) * tempo / 1e6 / div
        last_tick = tick
        if kind == "tempo":
            tempo = a
        elif kind == "on":
            open_notes.setdefault(a, []).append((secs, v))
        elif kind == "off" and open_notes.get(a):
            s, vel = open_notes[a].pop(0)
            notes.append((s, secs, a, vel))
    return sorted(notes)


def write_midi(path: Path, notes, tempo_us: int = 500000, div: int = 480):
    """A one-track MIDI file from (start s, end s, midi, velocity) notes."""
    evs = []
    for s, e, n, v in notes:
        evs.append((round(s * 1e6 / tempo_us * div), 0x90, n, max(1, min(127, v))))
        evs.append((round(e * 1e6 / tempo_us * div), 0x80, n, 0))
    evs.sort(key=lambda x: (x[0], x[1] == 0x90))

    def vl(v):
        out = [v & 0x7F]
        v >>= 7
        while v:
            out.insert(0, (v & 0x7F) | 0x80)
            v >>= 7
        return bytes(out)
    trk = bytearray(b"\x00\xFF\x51\x03" + tempo_us.to_bytes(3, "big"))
    last = 0
    for t, st, n, v in evs:
        trk += vl(t - last) + bytes([st, n, v])
        last = t
    trk += b"\x00\xFF\x2F\x00"
    Path(path).write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, div) + b"MTrk" + struct.pack(">I", len(trk)) + trk)


def rows(notes, t0: float, t1: float, step: float = 0.25, width: int = 6) -> list[str]:
    """Tracker rows for [t0, t1): one row per step, the notes that start in it (loudest first), '...' for none."""
    out = []
    t = t0
    while t < t1 - 1e-9:
        hits = sorted((n for n in notes if t <= n[0] < t + step), key=lambda n: -n[3])[:width]
        cells = " ".join(note_name(n[2]) for n in hits) or "..."
        out.append(f"{t:6.2f} | {cells}")
        t += step
    return out


def describe(notes, t0: float, t1: float) -> str:
    """One plain sentence about the music in a window: how busy, how high, what is held."""
    inside = [n for n in notes if t0 <= n[0] < t1]
    if not inside:
        held = [n for n in notes if n[0] < t0 < n[1]]
        return "silence" if not held else f"{len(held)} notes held from before"
    lo, hi = min(n[2] for n in inside), max(n[2] for n in inside)
    rate = len(inside) / max(0.001, t1 - t0)
    pcs = {}
    for n in inside:
        pcs[n[2] % 12] = pcs.get(n[2] % 12, 0) + (n[1] - n[0])
    top = [NAMES[p].rstrip("-") for p, _ in sorted(pcs.items(), key=lambda kv: -kv[1])[:3]]
    busy = "sparse" if rate < 2 else "steady" if rate < 6 else "busy"
    return f"{busy}, {len(inside)} notes from {note_name(lo)} to {note_name(hi)}, leaning on {' '.join(top)}"
