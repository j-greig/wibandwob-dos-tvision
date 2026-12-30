# The band: TR-808, TB-303, MS-20

Three instruments on one clock. Wib plays the TR-808, Wob the TB-303, Scramble the MS-20, and anyone can take a machine.

    exec_command name=band action=jam tempo=122            # opens all three; the players play by themselves
    exec_command name=band action=state                    # who plays what, the step, who waits, the part of the tune
    exec_command name=tb303 action=set cutoff=80 over=4000 # take the 303: a knob turned over four seconds
    exec_command name=band action=stop

Menu: View, "The Band plays". Each machine's badge is the face of whoever plays it.

## The clock (`app/band.cpp`)

- A TR-808 on sixteenths keeps the time. With none playing, the band keeps it.
- Whatever starts while something plays waits for the next bar (`transport: "waiting for the bar"`).
- One tempo: `band action=tempo bpm=`, or the tempo of any machine.
- MIDI clock, start and stop come in and go out (`docs/machine-sound.md`, MIDI).
- `jam` opens the three side by side from 160 x 50, one over another from 80 x 75, else overlapping. `open` only opens them.

## Playing with them

- A hand on a machine (mouse, key, MIDI or a command by anyone but its player) takes it. `state` lists it under `jam.taken`.
- Its player comes back at a bar line once that machine has been left alone for about eight bars.
- An agent that plays: read `band`, then send a whole phrase (`pattern=`, `slot=`, `over=`), not single notes. Changes to a line land
  where the line has got to; `slot=` lands on the next bar.
- `actor=wib|wob|scramble` says who plays, on the badge and to the ears.
- The tune: eight parts of four bars (`kTune` in `app/band_jam.cpp`). `from="all of us"` starts at a part. One `seed=` plays one tune.

## Commands

`action=help` names every knob. `action=midi_map` gives its controller number. `over=ms` turns knobs slowly.

| | TB-303 (`tb303`) | MS-20 (`ms20`) |
|---|---|---|
| line | `pattern="C C' . Eb!"`: `'` up, `,` down, `!` accent, `~` slide, `-` hold, `.` rest | the same |
| ready ones | `action=presets`, `preset=` | `action=patches`, `patch=` (`keep_line=1` leaves the notes) |
| new ones | `action=random seed=` | the same |
| own | `wave=saw\|square` | `plug from= to=`, `unplug`, `sockets`, `cat sound=purr\|mrrp\|meow`, `hear words= who=wib\|wob`, `input=in\|tr808\|tb303` |

- MS-20 cables: `cables="in.pitch>vco.cv in.trig>trig"`. The signal processor follows the pitch and level of what is plugged in.
- `hear words=` needs a voice on the machine. A desk inside a mindmap has none; `cat` works everywhere.

## MIDI

| | channel | numbers |
|---|---|---|
| TR-808 | 10 | Roland's TR-08 chart |
| TB-303 | 2 | Roland's TB-03 chart |
| MS-20 | 3 | our own; the original has no MIDI |

- Note 36 is the low C. A note over another slides. Velocity over 100 is an accent. Program change 0-15 chooses the pattern.
- In a browser the person must allow MIDI: click `MIDI CH 2` or `MIDI CH 3` on a panel, or `midi action=connect`. The words light up
  when something is plugged in. `outs=1` also plays what is plugged in.

## Code

- `app/sound/live.h`: an instrument worked out sample by sample inside the mixer. The 303 comes first and the MS-20 can listen to it.
- `app/tb303_voice.*`, `app/ms20_voice.*`: the sounds. `app/tb303_view.cpp`, `app/ms20_view.cpp`: the panels.
- `app/synth_panel.*`: what both panels share. A new instrument is a voice, a panel and its knobs.
- `app/note_line.*`: the sixteen-step line as text.
- Test: `python3 tests/resident/test_band.py` (20 s): the bar line, five minutes without drift, MIDI, the players, every patch.
