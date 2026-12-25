# The warm spot

One window at a time runs warm, and Scramble walks over and sleeps on it. It moves when you stop using that window.
Wib and Wob asked for it. Scramble said it was the only wish that mattered.

```
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒
▒▒▒┌────────── letter ──────────┐▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒
▒▒▒│                           ▲│▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒
▒▒▒│                           ▓│▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒z▒▒▒▒▒▒▒▒▒▒
▒▒▒│                           ▓│▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒/ᐠ▒-w-▒ᐟ\▒▒▒▒▒▒▒▒▒▒▒
▒▒▒│                           ▓│▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒(▒▒▒▒▒▒▒▒)∼∼▒▒▒▒▒▒▒▒▒
▒▒▒│                           ▓│▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒\______/▒▒▒▒▒▒▒▒▒▒▒▒
▒▒▒│                        ╔═[■]═≈════════════ notes ═══════════════[↑]═╗▒▒▒▒▒▒
▒▒▒│                        ║a warm spot: one window at a time runs warm▲║▒▒▒▒▒▒
▒▒▒└────────────────────────║,                                          ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║and Scramble walks over and sleeps on it.  ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▓║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒║                                           ▼║▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒└─══════════════════════════════════════════─┘▒▒▒▒▒▒
▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒▒
```

`notes` has been typed in, so it is the warm spot: the `≈` in its frame says so. Scramble came in from the left,
crossed the desk and lay down on it.

Code: `app/warm_spot.cpp` (a desk feature, `app/desk_feature.h`), `app/sound/tune.cpp` (her tune),
`tracks/scramble-theme.trk`. Test: `tests/resident/test_warm_spot.py`.

## Warmth

- Warmth is earned by use, read from the acts log (`acts`): the person's keys and mouse in a window, a resident's or
  a visitor's commands on it. What the app does by itself warms nothing, and neither does Scramble lying on it.
- A second of use is worth 1, however fast the typing. An act after a pause is worth 1 from the person and 3 from
  anyone else, whose one command can be a page. The most a window holds is 100.
- A window that is left loses half its warmth every 4 minutes.
- The warmest window with 20 or more is the warm spot. There is one or there is none. On a tie it stays where it is.
- The mark is one `≈` in the top edge of the frame, in the frame's own colours, so it reads in mono and in EGA. A
  window in front hides it. With a long title it moves to the corner. A frameless window has no mark.
- Dialogs, Scramble's own window and mosh shards are never warm.

Warmth is kept in memory only. A new desk is cold.

## Scramble

| she is | when |
|---|---|
| away | nothing has been warm for long enough yet, or she was sent home |
| walking | in from the far side of the desk, or from where she slept, three cells a step |
| settling, waking | she blinks and flicks her tail for a few seconds |
| asleep | on top of the window, at the right; in its bottom right corner when there is no clear room above it |
| being put down | the window closed under her: she comes down to the bare desk a row at a time, and stays |
| in her window | her own window (F8) is open. There is one Scramble, so she does not walk while she is in it |

She notices a new warm spot after 25 seconds. When the warmth moves she wakes, and then she follows. When everything
goes cold she sleeps on where she is. Asleep on a window she moves with it, and a window put in front hides her too.
A click on her goes to what is under her. With `resident_mode` set to `witness` she stays where she is.

Her drawings are the canon ones, whole: `scramble-asleep`, `scramble-sitting` and `scramble-blinking-tail-anim` in
`modules/wibwob-2026/primers`. The walk is two of them in turn, whose paws stand one cell apart. The test compares
them byte for byte. She is the desk sprite `scramble-on-the-desk` (`docs/desk-sprites.md`), so the IPC `screenshot`
does not show her, and `sprite_clear` with no name sends her off; she comes back when she next notices the warmth.

## Commands

| command | does |
|---|---|
| `warm_spot` | the state, below. Changes nothing and is not logged |
| `warm_window id= [by=20]` | warms a window by hand, -100 to 100 |
| `scramble_call [id=]` | calls her to a window (`front`: the one in front; none: the warm spot). She comes sooner than she would, stays 90 seconds, then goes to the warm spot if there is one |
| `scramble_home` | sends her home until she is called |
| `warm_rates [name=value ...]` | reads or sets the rates |

Tools > Desk things has Call Scramble (to the window in front) and Send Scramble home. Her comings and goings are in the
acts log as `scramble`.

    warm_spot
    -> {"ok":true,"standing":"data","on":true,
        "says":"w2 \"notes\" is the warm spot. Scramble is asleep on top of w2 \"notes\".",
        "warm":"w2","warm_for_s":12.5,
        "windows":[{"id":"w2","title":"notes","warmth":11.2,"used_s_ago":6.0,"by":"person"}, ...],
        "scramble":{"doing":"asleep","for_s":9.3,"on":"w2","perch":"title","to":"","called_to":"","called_by":"",
                    "x":59,"y":8,"steps":24},
        "tune":{"track":"scramble-theme","on":true,"played":1,"playing":false},
        "rates":{"threshold":20,"half_life":240, ...}}

`x`,`y` are her left cell and the row of her paws, in desk cells. `perch` is `title`, `corner` or `desk`.

| rate | default | |
|---|---|---|
| `threshold` | 20 | warmth needed to be the warm spot |
| `half_life` | 240 | seconds |
| `notice` | 25 | seconds before she gets up; a fifth of it when she is called |
| `stretch` | 4 | seconds to wake, and to lie down |
| `step_ms`, `stride` | 320, 3 | a step, in milliseconds and cells |
| `linger` | 90 | seconds she stays where she was called |
| `tune_rest` | 3600 | seconds, see below |

`WWDOS_WARM_RATES="threshold=5 notice=1"` sets them at start, which is how the test takes seconds. `WWDOS_WARM=0`
switches the warm spot and Scramble's walks off; the resident test desks (`resident_lib.py`) set it, and so should a
filmed show that wants an empty desk.

## Her tune

`tracks/scramble-theme.trk`: two bars of three and a downbeat, about three seconds, on the FM `chip` and `pluck`.
Three steps down, the same three smaller, a stop while she looks at you, and then she sits. It opens in the tracker
like any song (`open_tracker track=scramble-theme`).

It plays by itself in two places only:

- when she arrives on the desk, walking or in her own window, unless it played in the last ten minutes;
- softly, when she lies down on a new warm spot, unless it played in the last hour (`tune_rest`; arriving needs a
  sixth of it).

`hear` gives its notes with `"who":"scramble"`. It goes out through the machine's one mixer, so the synth's mute
(`WWDOS_SYNTH_AUDIO=0`) and `WWDOS_SOUND_OUT=null` silence it. `WWDOS_SCRAMBLE_TUNE=0` leaves it out altogether.
