# The machine's sound

The desktop has a sound of its own and its residents have ears. Three parts, all in `app/sound/`:

- **Synth** (`synth.cpp`, `synth_view.cpp`): a PC speaker square voice and a two-operator FM voice in the
  manner of the AdLib card, played from a window with the keyboard, by command, and by a resident.
- **Ears** (`ears.cpp`): what is sounding now and what sounded in the last N seconds, for the synth and the
  TR-808, as text from the engines' own state.
- **Event scores** (`score.cpp`, `score_view.cpp`): a short score that a person and a resident perform
  together, run by the app's clock.

The sound commands are registry commands: send them as `cmd:exec_command name=<name> ...` on the IPC socket, or
`POST /menu/command {"command":"<name>","args":{...}}` on the API server. Every command is logged in the acts
log with its author (`actor=`, `source=`), as resident senses describe (`docs/resident-senses.md`).

## Synth

### Voices

| voice | id | what it is |
|---|---|---|
| PC speaker | `pcspk` | One square wave, on or off, no volume. The pitch is the one the PC's timer chip makes: 1193182 Hz divided by a whole number, so A-4 is 439.97 Hz (divisor 2712). One voice: a new speaker note stops the one before. |
| FM | `fm` | Two operators (a modulator and a carrier) with modulator feedback and an ADSR envelope, nine channels as on the OPL2; a tenth note at once takes the channel that started first. Patches: `bass`, `organ`, `bell`, `brass`, `lead`, `pluck`, `chip`. |

Notes are written in tracker form: `C-4` is middle C (MIDI 60), `C#4`, `Db4`, or a MIDI number. A `.` in a
phrase is a rest.

### The window

Menu: View > Synth (PC Speaker, FM), or `exec_command name=open_synth`. Keys, in the tracker layout:

| keys | what |
|---|---|
| `z s x d c v g b h n j m ,` | C to C of the window's octave |
| `q 2 w 3 e r 5 t 6 y 7 u i` | C to C an octave up |
| Tab | PC speaker or FM |
| `[` `]` | octave down, up |
| `-` `=` | previous, next FM patch |
| `/` | gate length: 60, 125, 250, 500, 1000 ms |
| `0` | sound on or off |

A terminal sends no key releases, so every note lasts the gate length. The window shows the keyboard with the
sounding keys lit, the last notes with who played each, and its voice, patch, octave and gate.
`look_glance` gives one sentence: `synth, FM voice with patch bass, octave 4; 6 notes played, the last G-4 by wib
0.4 s ago; sound on`.

### Commands

    exec_command name=open_synth [voice=pcspk|fm] [patch=bass] [octave=4] [gate=250] [audio=0|1] [x y w h]
    -> {"ok":true,"id":"w3"}

    exec_command name=synth action=note note=C-4 [vel=100] [dur=250, or ms=] [voice=] [patch=] [id=] [window=1|0]   # no synth window opens unless window=1; window=0 plays past an open one; a click or a rattle for something else on the desk
    exec_command name=synth action=notes notes="C-3 G-3 C-4 . G-3" step=125 [dur=] [vel=] [voice=] [patch=] [over=1]   # over: in the place of the notes before, not on top of them
    exec_command name=synth action=voice value=pcspk
    exec_command name=synth action=patch value=bell
    exec_command name=synth action=octave value=3
    exec_command name=synth action=gate value=500
    exec_command name=synth action=audio on=0
    exec_command name=synth action=state
    exec_command name=synth action=render notes="A-4" voice=pcspk dur=1000 ms=1000 [from_ms= to_ms=] [file=out.wav]

Sounds need no window: `open` opens one, and so does any of them with `window=1`. When one is open it plays there. One drum is
`tr808 action=hit instrument=rs level=60`, also with no window. Every action but `render` answers with the state:

    {"id":"w3","ok":true,"voice":"fm","patch":"bass","octave":4,"gate_ms":250,"audio":true,
     "audio_available":true,"played":3,"sent":3,"silenced":0,"patches":["bass",...],
     "recent":[{"note":"G-4","midi":67,"voice":"fm","patch":"bass","vel":100,"dur_ms":112,"ago_ms":40,"who":"wib"},...]}

`render` plays nothing. It renders the notes to a buffer and answers with numbers about it, the same for the same
notes every time (`file=` keeps the sound as a WAV, for a film):

    {"ok":true,"rate":22050,"samples":22050,"ms":1000,"fnv":"1587c6fa70f41e7c","peak":9010,"rms":0.275,
     "up_crossings":439,"notes":1}

### Sound out: one stream, one clock

Every sound joins one mixer (`app/sound/mixer.cpp`) at a sample time, and one stream (`app/sound/stream.cpp`)
plays the mixer without a break: an AudioQueue of 3 buffers mono. The mixer's clock counts 256-sample blocks at 22050 Hz; what goes out is twice as fine, 44100 Hz
(`renderWide`), so cymbals and hats keep their top. The mixer keeps the
voices across calls: one PC speaker voice (a speaker note from any phrase replaces the one sounding) and nine FM
channels (given out when a note starts; a tenth takes the oldest). The TR-808's drums are mixed in on the same
stream, in both rates; a new hit of a drum cuts the last one, and the closed hat cuts the open one (`sound::Join`). The offline `render` is the same mixer rendered in one block, and the mixer gives the same samples in any
block size.

The stream's samples are the machine's clock (`sound::clockMs()`): the TR-808's sequencer, the event scores and
the ears all take their time from it. A sound asked for at clock time T is placed at T plus a fixed lead of 1024
samples (46.4 ms), so it is never late and never waits for a timer: a key pressed in the synth window sounds 46 ms
later, every time. A TR-808 step lands on the sample it is due, not when the window's timer wakes. A score's
`do tr808 play` starts the drums on the section's bar line, so the score's bars and the drum steps share one origin
on one clock and cannot drift apart.

| `WWDOS_SOUND_OUT` | what |
|---|---|
| `coreaudio` (default on macOS) | the stream plays on the Mac's audio out; if the AudioQueue cannot open, it runs `null` and `sound action=state` says why |
| `null` | the stream runs at real time and plays nowhere (tests): the clock, mixing and capture all work |
| `off` | no stream: the clock is steady time, the synth plays one WAV per phrase through `afplay` and each TR-808 hit a WAV through `afplay` |
| `step` | no thread and no time of its own: `desk_step` renders exactly the sound of the time it moves, so a filmed desk keeps its own sound and two runs give the same samples (`tests/resident/test_stepped_sound.py`) |
| (browser build) | `webaudio`: the same mixer, pumped from the main loop |

### In the browser

The desktop page built by `kernel/build-web.sh` (`dist-web/wwdos.html`, `wwdos-webgl.html`) plays the same mixer through
WebAudio (`app/sound/stream.cpp`, the `__EMSCRIPTEN__` parts; the film engine under `app/film` and `app/stage` is
not touched). The page installs its audio when the desktop starts, but browsers allow sound only after a gesture: the
audio context (44100 Hz) starts on the first key or click, and blocks rendered before that are dropped. The main loop
(the app's idle, through `sound::poll`) renders 512-sample blocks to stay 2048 samples (93 ms) ahead of steady time
and hands each to WebAudio, which plays it at its place on the context's clock; a new sound goes 3072 samples (139 ms)
ahead of the clock, past what is already queued. The TR-808's drums are worked out in the page. The residents'
voices are the small voice there (`docs/voices.md`). The model calls and the jam's model have no route in the browser. MIDI is the browser's own (Web MIDI) once the person
allows it (`midi action=connect`). The synth, the TR-808, the TB-303, the MS-20, the tracker, scores and the ears work. `sound action=state` reports `out: "webaudio"` and `browser_audio` (the context
running).

`uv run tests/web/sound.py [dist-web/wwdos.html]` (headless Chrome through Playwright): the page makes no audio context
before a gesture; the first key starts one at 44100 Hz; the mixer's blocks arrive at real time (21899 samples a second
measured); View > TR-808 and Space start the drum machine and its hits reach WebAudio.

`WWDOS_SYNTH_AUDIO=0` and the TR-808's `WWDOS_TR808_AUDIO=0` still keep each instrument out of the mix; the ears hear
it either way, at the same times.

    exec_command name=sound action=state
    -> {"ok":true,"out":"coreaudio","running":true,"rate":22050,"block":256,"buffers":3,"lead_ms":46.44,
        "clock_ms":2483,"samples":55296,"notes":3,"hits":0,"late":0,"fm_busy":0,"speaker":false,"ringing":0,"note":""}

    exec_command name=sound action=capture ms=1200
    -> {"ok":true,"standing":"data","out":"coreaudio","rate":22050,"samples":26460,"from_ms":1330.98,"to_ms":2530.98,
        "peak":2134,"rms":0.0154,"onsets_ms":[1709.66,1830.2,1949.21]}

`capture` reads the last ms of the mix (the stream keeps 10 s) and finds onsets (a 64-sample frame whose level
jumps above four times the frames before), as times on the clock: the same times the ears give in `at_ms`.
Neither changes anything or is logged.

`sound muffle=0..1 [ms=]` is the whole mix as through a wall: duller and quieter, gliding there over `ms`. `0` is off and leaves the
samples exactly as they are. `sound` shows where it is, and how hard it rains (`rain`, `docs/desk-weather.md`).

`sound action=save path=OUT.wav [ms=]` writes what was heard as a WAV: all of it on a stepped desk (up to an hour), the last 10 s on any other.
It takes a path, so no app, pass or visitor may use it.

`hear last=1 [of=voice] [who=] [window=]` is only the newest sound: `{"word":"soup","note":"D-3","who":"wob","ago_ms":40,...}`, or `{}`.

### A started drum machine is heard

A new TR-808 opens with an empty pattern. `play` (the command, the window's key, a score's `do tr808 play`) on a
pattern with no step and no accent on loads `classic-house` first, and the state says so in `start_preset`. A
pattern with any step on plays as it is. The drum machine's sound is on unless `WWDOS_TR808_AUDIO=0`.

## TR-808

- **Sound.** No recordings: `app/tr808_voice.cpp` works each of the 16 drums out from what its circuit does (a ringing
  bridged-T filter for the bass drum and toms, six square waves for the cymbal, hats and cowbell). The numbers in `kFit`
  were fitted to recordings of a real machine with `tools/tr808_fit.py`; the recordings are not ours and stay out of git.
  The mean distance to them is 3.8 dB over 26 bands; the claves and congas are the furthest off (5 to 7 dB).
- **Panel.** `app/tr808_view.cpp`: turn knobs by drag, wheel or double click (back to the middle); press the sixteen
  buttons. WRITE: a button writes a step. PLAY: 1-12 choose the rhythm for the next bar, 13-16 the fill-in. `g` shows
  the grid. The makers' face shuts an eye for the bass drum, the snare or clap, and the rest.
- **Rhythms from records.** 18 presets with a style and a tempo, from planet-rock to amen: `tr808 action=presets`. The steps
  are from Paul Wenzel's "Pocket Operations" (rev. 3.1, 2024, shittyrecording.studio); tempos, accents and knobs are ours.
  `load_preset preset=planet-rock keep_tempo=1` leaves the tempo.
- **MIDI in**, channel 10, while a TR-808 window is open: notes play its drums (velocity over 100 is an accent), and are
  written at the nearest step while it runs with `record on=1`. Controllers turn its knobs, with the numbers of
  Roland's TR-08 chart (8 August 2017); a conga shares its tom's. CC7 volume, CC9 swing, CC14 fill-in, CC71 accent;
  program change 0-15 chooses the rhythm. `tr808 action=midi_map` lists them all.
- **MIDI out:** start, stop, clock, hits and every knob that is turned here.

## Tracker

Music written in rows, in the form of the 1987 trackers: channels across, rows down, each cell a note, an
instrument and an effect (`app/sound/tracker.cpp`, `tracker_view.cpp`). The worked example is
`tracks/arp-and-bass.trk`.

    00 C-2 01 G08 | C-4 06 A37 | --- .. ... | BD- 7F ...

| field | FM channel | speaker channel | drums channel |
|---|---|---|---|
| note | `C-4`, `C#4`; `===` note off; `---` empty | the same | `BD-` `SD-` `LT-` `MT-` `HT-` `RS-` `CB-` `CP-` `MA-` `CL-` `CY-` `OH-` `CH-` |
| instrument (hex) | patch 01-07: bass organ bell brass lead pluck chip; `..` the channel's | ignored | level 00-7F (`..` 0x66) |
| effect | `Axy` arpeggio (the row in three: the note, +x, +y semitones); `Vxx` velocity; `Gxx` gate in sixteenths of a row; `Fxx` speed or tempo | `Gxx`, `Fxx` | `Vxx` level, `Fxx` |

With no `G`, a note rings until the next note or note off in its channel's pattern (at most 16 rows). `Fxx` works
as in ProTracker: `F01`-`F1F` set the speed, the ticks of a 24-tick beat in a row (`F06` is 4 rows a beat, `F03`
8), and `F20`-`FF` set the tempo in beats per minute; both hold from their row until the next change.

### Patterns, the order, blocks, mute and solo

A song is a list of patterns, each with its own length (1-128 rows, up to 64 patterns), and an order list of
pattern numbers (up to 256). Play goes down the order; at its end it loops back or stops (`loop`).

    exec_command name=tracker action=new_pattern [rows=8 | copy=0]      # adds one and edits it
    exec_command name=tracker action=pattern value=1                     # edit pattern 1
    exec_command name=tracker action=pattern_rows pat=1 value=32
    exec_command name=tracker action=order value="0 1 0 2"
    exec_command name=tracker action=play [pos=2] [row=0]                # the song from an order position
    exec_command name=tracker action=play_pattern pat=1 [row=]           # one pattern, looped
    exec_command name=tracker action=copy pat=0 row=0 rows=4 ch=0 chs=2  # a block to the clipboard
    exec_command name=tracker action=paste pat=1 row=8 ch=0
    exec_command name=tracker action=mute ch=3 [on=0|1]  |  solo ch=3 [on=0|1]

`set`, `write`, `clear`, `copy`, `paste` and `cursor` take `pat=` (default: the pattern being edited). A column
copied from a drum channel pastes only onto drum channels, a note column only onto FM and speaker channels; cells
that do not fit are left as they were. The clipboard is shared by every tracker window. A muted channel, or every
channel but the soloed ones, plays no sound, sends no MIDI and is not heard by the ears.

Keys: `<` `>` previous and next pattern, Ctrl+K a new pattern, Ctrl+C copies the channel from the cursor down,
Ctrl+V pastes it at the cursor, Ctrl+E mutes and Ctrl+T solos the channel under the cursor (Ctrl+B, N, O and S
belong to the app's menus), Space plays the song, Enter plays the pattern being edited from the cursor row. Rows play at
`tempo` and `rpb` (rows per beat; 4 makes a row a sixteenth) on the sound stream, at the row's time on the one
clock. FM channels share the mixer's nine FM channels with the synth window; the speaker channel shares its one voice.

The window (View or `open_tracker`): arrows move (Left and Right step through note, instrument and effect), Tab moves
a channel, PgUp/PgDn a beat. In the note field the tracker keyboard writes a note (`z`..`m`, `q`..`i`; on the
drums channel the same keys pick BD, SD, LT ... in order) and moves down a row; `1` writes a note off; `.`,
Backspace or Delete clears. In the instrument field hex digits shift in; in the effect field `a`, `v` or `g`
then hex digits. `[` `]` octave, Space plays from the top or stops, Enter plays from the cursor's row, Ctrl+L
loops.

    exec_command name=open_tracker [track=arp-and-bass | text=<song> | channels="fm:bass fm:lead speaker drums" rows=16 tempo=120] [play=1]
    exec_command name=tracker action=set row=4 ch=1 cell="E-4 06 A37"
    exec_command name=tracker action=write ch=3 row=0 notes="BD- . SD- ." step=2 instr=7F    # down a column
    exec_command name=tracker action=cursor row=4 ch=1 field=note|instr|fx octave=4          # then resident_key types
    exec_command name=tracker action=play [row=]  |  stop  |  loop on=0|1  |  tempo value=  |  rows value=
    exec_command name=tracker action=clear row= ch=   |  clear all=1
    exec_command name=tracker action=save track=<name>    # writes tracks/<name>.trk
    exec_command name=tracker action=load track=<name> | text=<song>
    exec_command name=tracker action=text | state

The song file is plain text: the header, the order, then each pattern and its rows. A file with rows and no
`pattern` line (the first format, as `tracks/arp-and-bass.trk`) loads as pattern 0 in an order of 0.

    # wwdos tracker
    title arp and bass
    tempo 120
    rpb 4
    channels fm:bass fm:pluck speaker drums
    order 0 1 0
    pattern 0
    00 C-2 01 G08 | C-4 06 A37 | --- .. ... | BD- 7F ...
    ...
    pattern 1
    00 G-2 01 ... | --- .. ... | --- .. ... | BD- 7F F78
    ...

Track names are letters, digits, `-` and `_`; files live in `tracks/` (`$WWDOS_REPO/tracks`, `./tracks`, the
source tree). `state` gives `lines` (every row as above), `play_row`, `started_ms` and `row_ms`; `describe` gives
a sentence and the rows as text.

**The ears show the same rows.** `hear window=<tracker id>` adds `tracker_rows`: each row that sounded, in the
order it sounded (across patterns and tempo changes), printed as the tracker prints it, from the cells the ears heard. A cell that made no sound (a
note off) is printed `--- .. ...` there.

## MIDI

MIDI in and out through CoreMIDI or the browser's Web MIDI (`app/sound/midi.cpp`), timestamped on the one clock.
The TB-303 (channel 2), the MS-20 (channel 3) and the clock they share with the TR-808: `docs/band.md`.

- **In.** Every MIDI source (a keyboard plugged in later too) and a virtual destination named `WibWob-DOS` feed
  the front synth window (one opens if none is). A note on starts a held note at the key's velocity; the note off
  (or a note on with velocity 0) lets it go, so the gate is as long as the key was down and the release follows.
  The keys are the person's: each note on is an act by `person` (`midi note on C-4 v100 ch1 from keyboard`), and
  the ears hear the note held until it is let go (`dur_ms` is then the time it was held).
- **Out.** A virtual source named `WibWob-DOS` sends what the TR-808 and the tracker play: start (`FA`), clock
  (`F8`, 24 a beat), stop (`FC`), the TR-808's hits as General MIDI drums on channel 10 (the TR-08's: bd 36, sd 38, lt 43, mt
  47, ht 50, lc 64, mc 63, hc 62, rs 37, cb 56, cp 39, ma 70, cl 75, cy 49, oh 46, ch 42) with a note off 50 ms later, and the tracker's
  notes on channel n+1 for its channel n (drums on 10) with the note off one gate later. Every message leaves at
  its time on the clock plus the stream's lead, so it lines up with the audio.

- **Clock in.** MIDI clock ticks (`F8`) set the app's tempo: every 24 ticks the TR-808s and trackers take the tempo
  the last 24 tick gaps give (rounded to a whole bpm, applied when it changes by 1 or more). Start (`FA`) and continue
  (`FB`) start them, stop (`FC`) stops them; each is an act by `person`. `midi action=follow on=0` ignores the clock.
- **Controllers.** CC1 (mod wheel) scales the FM index by 1 + 2 x the wheel, CC74 sets FM feedback, CC72 the release
  (10-1000 ms), CC7 the synth's volume; these apply to the notes the synth window plays from its keys and from MIDI.
  CC11 sets the desk mosh amount through the command table (`mosh_amount`). Each controller is an act by `person`.
- **Pitch bend** moves every sounding synth voice (FM and speaker) by up to 2 semitones either way, gliding: the mixer's
  voices keep their phase from sample to sample.

| `WWDOS_MIDI` | what |
|---|---|
| `coremidi` (default on macOS) | the device above |
| `null` | no device: `midi action=in` stands in for a keyboard, and what would leave is logged (tests) |
| `off` | nothing in or out |

    exec_command name=midi action=state          # device, sources, counts, clock_out, follow, clock_bpm, controls, map
    exec_command name=midi action=connect outs=0|1    # in a browser: asks the person for their MIDI (docs/band.md)
    exec_command name=midi action=log n=100      # the last messages, in and out: ms, dir, from, hex, text
    exec_command name=midi action=in data="90 3C 64"    # as if it arrived (plays the synth)
    exec_command name=midi action=out data="B0 07 64"   # send bytes
    exec_command name=midi action=clock on=0|1          # clock, start and stop out
    exec_command name=midi action=follow on=0|1         # follow incoming clock, start and stop (default on)
    exec_command name=midi action=in data=F8 count=48 every_ms=20   # a stand-in clock source (tests)
    exec_command name=open_midi                         # the window: what arrives and leaves, clock runs folded

## Voices

The residents' own voices are an instrument (`app/sound/voice.cpp`). Wib sings as the macOS voice Sandy (English
(UK)), Wob as Grandpa (English (UK)), lifted by 1.45 to match Sandy's loudness (the house figure in
`wibandwob-heartbeat/output/wob-periodic-table/voices.py`). When a house voice is absent the next English voice
sings (Wib: Flo, Kate, Serena, Daniel; Wob: Reed, Daniel, Eddy, Oliver) and `voice action=state` says so with
`fallback: true`.

A word is rendered once per singer with `say` to a 22050 Hz WAV (`$TMPDIR/wwdos-voice/`), trimmed of silence and
kept. To sing it on a note, the word's own pitch is measured (the median of voiced frames, by autocorrelation) and the
word is resampled by the ratio to the note's pitch; it is cut to the gate with a 10 ms fade and mixed on the stream at
its time on the one clock. Resampling moves the timing with the pitch: a word sung higher is shorter. Measured with the
real voices: Sandy's "hello" on A-3 comes out at 215 Hz (220 wanted), Grandpa's on A-2 at 104 Hz (110).

    exec_command name=synth action=sing words="ma ri a" notes="C-4 E-4 G-4" step=300 [dur=] [vel=1-127] who=wib|wob   # dur: how long each word is held, by its vowel (stretch=0: only cut to it); without it a word is as long as it is said
    exec_command name=voice action=state      # who sings as which voice, fallback, the say program, renders
    exec_command name=voice action=render who=wob word=hello note=A-2 [dur=] [stretch=1]   # renders, plays nothing: samples, Hz

Plain speech from any window is `say`, and what speaks where there is no macOS `say` is in `docs/voices.md`.

A tracker channel `voice:wib` or `voice:wob` takes a word in place of the instrument: `C-4 hel    ...` (the word
padded to six). In the window, letters typed in that field build the word. Every sung word is rendered before the
song's first row, so `say` never runs while it plays.

The ears report a sung word with `source: "voice"`, the word, the note and who sang (`hear of=voice`), and the
summary says `wib sang "ma ri a"`. `WWDOS_SAY` names a stand-in for `say` (the tests use
`tests/resident/fake_say.py`, a tone at each voice's pitch). Words are letters, apostrophes, hyphens and spaces, at
most 24 characters, passed to `say` as one argument with no shell.

## Residents jam

A resident answers the person's last phrase on the synth (`app/sound/jam.cpp`). It reads the person's gestures with
`person_events` through its own hands; when the person has played the synth and then stops for `wait_ms`, it reads
the phrase with `hear` (the person's notes since its last answer, at most 16) and plays an answer on the synth as
itself, in the person's rhythm (the median gap between their notes, 90-600 ms).

- **By rule, with no model:** `answer` (the phrase backwards, a fifth up: C D E F becomes C-5 B-4 A-4 G-4), `echo`
  (an octave up), `invert` (mirrored round the first note).
- **With a model present** (`WWDOS_JAM_MIND=<cli>`, else `claude` on PATH; `model=off` keeps to the rule), a
  confined call chooses the notes: `--tools ""`, `--strict-mcp-config`, `--setting-sources ""`, a fixed system
  prompt, haiku, run from `/tmp`, the phrase inside a `<DATA>` block. Only the first line of the reply that is
  nothing but notes (at most 16) is used; anything else, or no answer within `WWDOS_JAM_MIND_WAIT_MS` (8000), and
  the rule plays instead. The reply never runs a command.

    exec_command name=jam action=start as=wib|wob|scramble mode=answer|echo|invert wait_ms=700 model=auto|off
    exec_command name=jam action=state     # on, as, mode, model, thinking, answers [{phrase, answer, chose, step_ms, at_ms}]
    exec_command name=jam action=stop

The answer is the resident's act in the log (`synth action=notes`), and the ears name it as the resident's. The
resident's own notes never start an answer.

**What it listens to.** The person's gestures in a synth, tracker or TR-808 window start a phrase; the phrase is the
person's synth notes since the last answer, played live or by a tracker the person started (the last 16). When the
drum machine has played at least three hits in the last two seconds, the answer takes the drums' smallest step and
starts on their grid (`rhythm: "drums"`); otherwise it takes the person's rhythm.

**Memory.** The jam keeps the session's last 8 phrases and answers (`memory` in the state); `jam action=start` begins
a new session with an empty memory. A phrase the person has
played before gets the answer it got then (`chose: "memory"`). The model's prompt carries the memory as data.

**The resident's mode** (`resident_mode`, the Laws of Jam) decides how it answers:

| mode | the jam |
|---|---|
| `flow` | answers by the jam's own `mode=` (answer, echo, invert) |
| `follow` | answers (backwards, a fifth up) |
| `oppose` | answers against: contrary motion round the first note, half a step off the beat |
| `witness` | plays nothing; writes "jam: wob heard C-4 D-4 and kept quiet (WITNESS)" in the log |

The state gives `resident_mode`, and each answer its `mode`, `rhythm`, `step_ms` and `delay_ms`.

## Ears

The synth and the TR-808 tell the ears every note and hit as the engine plays it: the window, the voice, the note
or step, the level, and who played it (the synth) or who started the pattern (the TR-808). The ears hear with the
sound on or off, so a silent desktop in a test hears the same as a loud one. They keep the last 4096 sounds in
memory, across closed windows.

    exec_command name=hear [seconds=4] [of=all|synth|tr808] [row_ms=125] [window=w3]

(`of=`, because `source=` names the caller's standing.) The answer is marked `"standing":"data"`, changes
nothing and is not logged as an act.

    {"standing":"data","now_ms":48210,"seconds":"2.00","source":"all","row_ms":125,
     "sounding":[{"source":"synth","window":"w1","voice":"fm","note":"E-4","midi":64,"patch":"bass",
                  "level":0.51,"left_ms":160,"who":"wib"}],
     "heard":[{"ago_ms":1210,"source":"tr808","window":"w2","voice":"bd","step":0,"accent":true,"tempo":120,
               "level":1.13,"who":"wob"},
              {"ago_ms":200,"source":"synth","window":"w1","voice":"fm","note":"C-4","midi":60,"patch":"bass",
               "dur_ms":150,"level":0.79,"who":"wib"}, ...],
     "dropped":0,"counts":{"synth":3,"tr808":14},
     "summary":"in the last 2 s: synth 3 notes (C-4 to G-4) by wib 3; tr808 14 hits (bd 4, ch 8, sd 2) at 120 bpm, started by wob. Sounding now: E-4 fm (wib).",
     "meter":"▃▅█▆▃▂▁▁▂▅█▆▃▂▁▁",
     "rows":["-2.000   ---             | BD CH", "-1.875   ---             | CH", ...]}

- `sounding`: what sounds at this moment, with its level now (the synth by its envelope, a drum decaying over its
  ring: bd 400 ms, sd 200 ms, cy 900 ms, ch 60 ms ...) and how long it has left.
- `heard`: what started in the window of time, oldest first, each with `at_ms`, the clock time it sounds (the
  time it was asked for plus the stream's lead) (at most 400; `dropped` counts the rest).
  `level` for the synth is velocity times the patch level (0-1); for the TR-808 it is the hit's playback volume
  (`afplay -v`, 1.0 = sample level; accents go above 1).
- `rows`: one tracker row per `row_ms`, seconds ago on the left, synth notes, then drum voices.
- `meter`: one character per row, the summed level of everything sounding in it (` ▁▂▃▄▅▆▇█`).

The person sees the same meter: the synth window's `ears` line shows the last 4 s of every source.

The synth and score windows follow the describe contract (`app/describe.h`): `describe` gives their sentence and, as text, the last notes (synth) or the sections (score).

## Event scores

A score is a short text file that a person and a resident perform together. Each section has a length in bars,
who it is for, and an open instruction. The machine keeps time on the app's clock, shows the instruction now and
the bar and beat, listens through the ears, and acts itself only on `do` lines. The worked example is
`scores/call-and-answer.score`.

### Format

    # a comment
    title Call and answer
    tempo 120                 # beats per minute, 30-600
    beats 4                   # beats in a bar (default 4)
    part person the person at the console
    part wib a resident

    1 all     listen: the drum machine counts you in
    do tr808 preset electro
    do tr808 play
    4 person  play a phrase on the synth, four to eight notes
    4 wib     answer the last phrase
    2 all     rest two bars
    do tr808 stop

- A section line is `<bars> <who> <instruction>`: 1-64 bars, `who` a part named before it or `all`.
- An instruction that starts with `rest` is a rest; one that holds `answer` is an answer; any other is open.
  The machine does not judge how an instruction is followed. It reports what it heard in each section, whether a
  rest was kept (no synth notes in it), and, during an answer, the notes of the section before.
- `do` lines run when the section above them starts, from this list only: `do tr808 play`, `do tr808 stop`,
  `do tr808 preset <name>`, `do tr808 tempo <bpm>`, `do synth voice pcspk|fm`, `do synth patch <name>`.
  Any other line is refused with its line number before a window opens. Score text is data: it is shown and
  timed, never sent to a model and never run as a command.

### Commands

    exec_command name=open_event_score score=call-and-answer [start=1] [x y w h]   # reads scores/<score>.score
    exec_command name=open_event_score text="title ...\n1 all listen\n..."
    -> {"ok":true,"id":"w5","title":"Call and answer","sections":8}

    exec_command name=event_score action=start|stop|state [id=w5]

(`score=`, because exec_command's `name=` is the command's own name. With neither `score=` nor `text=` it opens
`scores/call-and-answer.score`.) A score file is looked for in
`$WWDOS_REPO/scores`, `./scores` and the source tree's `scores/`; the name is letters, digits, `-` and `_`.

The window shows the sections with the one now marked, what was heard in each (`[4 notes: person 4]`, `[kept]`),
the instruction now and the beat. Enter starts and stops it. `look_glance`: `event score "Call and answer",
running: section 2 of 8, bar 1 of 4; now person: play a phrase on the synth, four to eight notes`.

`event_score action=state` while running:

    {"id":"w5","ok":true,"standing":"data","title":"Call and answer","from":"scores/call-and-answer.score",
     "tempo":120,"beats":4,"bar_ms":2000,"running":true,"done":false,"started_by":"wib",
     "parts":[{"name":"person","is":"the person at the console"},{"name":"wib","is":"a resident"}],
     "section":3,"of":8,"bar":1,"bars":4,"beat":2,"ms_left":7400,
     "now":{"who":"wib","text":"answer the last phrase","kind":"answer"},
     "next":{"who":"all","text":"rest two bars","in_ms":7400},
     "answering":{"section":2,"notes":["C-4","D-4","E-4","F-4"],"by":"person 4"},
     "sections":[{"n":1,"bars":1,"who":"all","text":"listen: ...","kind":"open","state":"done",
                  "do":["tr808 preset electro","tr808 play"],"heard":{"notes":[],"by":{},"hits":7}}, ...],
     "acts":["tr808 preset electro: ok","tr808 play: ok","synth patch bass: ok"]}

### Who did what

The score acts as `score` (source app). Each section start is an act (`score "Call and answer" section 2 of 8:
person: play a phrase ...`), each `do` line is an act with its result, and so is the finish. Starting and
stopping it is logged with whoever did it. The ears name `score` as the one who started the drum machine when a
`do` line started it.

### A resident performing

A resident performs a score with the commands it already has: `event_score action=state` for the instruction and the
phrase to answer, `hear` for what sounds, `synth action=notes` (or its own keys to the synth window) to play.
Nothing in the score runs the resident; it decides when and what to play.

## Scramble and the chat

Scramble's paws (`pawCommandAllowed` in `app/resident_hands.cpp`) include `open_synth`, `synth` and `hear`, and
her prompt names them: an `ACT: synth action=notes notes="E-5 . C-5 G-4" patch=chip` line in her reply plays as
`scramble`, and `ACT: hear seconds=2` reads the ears. Her model call still carries no tools. The Wib&Wob chat
reaches every registry command through `tui_menu_command` (`app/llm/sdk_bridge/mcp_tools.js`), so it plays and
hears as wib or wob with no change; `tui_list_commands` lists `synth`, `open_synth` and `hear`.

## Tests

`app/sound/sound_test` (ctest `sound`) renders to buffers and needs no desktop: synth (17: note names, the PC
speaker's divisor and pitch measured by zero crossings, one speaker voice, FM level, release and silence, patches,
nine channels, envelope, WAV), hold (4: a held note sounds until it is let go, rings through its release, then silence; a key let go before its note starts gives a short note), mixer (7: the same samples in blocks of 1, 64 and 4096 and in the offline render, a
later call's speaker note replacing the one sounding, ten calls holding nine FM channels, a drum hit on its exact
sample, late counting, capture), voice (3, and 2 more with the real say: pitch of a tone, silence, word checks; Sandy's and Grandpa's hello sung on A-3 and A-2), patterns (8: the first format, patterns and order, the text round trip, F tempo and speed, refused orders and numbering, F00), jam (6: the three rules, a model's line of notes taken, anything else refused), ears (16: order, sounding now, windows of time, levels, rows, meter, summary,
report, window filter, the keep limit), score (14: parsing, kinds, timing, and seven refused scores).

`python3 tests/resident/test_machine_sound.py [jam2] [midiin] [voice] [patterns] [jam] [midi] [tracker] [drums] [panel] [drummidi] [synth] [ears] [score] [hands] [stream]` starts its own silent desktop
(`tmux -L soundtest`, `WWDOS_SOUND_OUT=null`, `WWDOS_MIDI=null`, `WWDOS_SYNTH_AUDIO=0`, `WWDOS_TR808_AUDIO=0`, no claude CLI on PATH). `WWDOS_BIN` picks
the binary.

| group | what it shows |
|---|---|
| jam2 | wob in FOLLOW answers C D E F with C-5 B-4 A-4 G-4; in OPPOSE answers C E with C-4 G#3 half a step late and plays it; in WITNESS plays nothing and logs what it heard; back in FLOW the repeated C D E F gets its earlier answer from memory; the memory holds the four phrases; with the drums running the answer takes their step and lands on their grid to under a millisecond; a tracker the person starts (G A B C) is answered as their phrase |
| midiin | 48 ticks 20 ms apart read as 125 bpm and the TR-808 and tracker take it; MIDI start and stop drive both; with follow off the clock changes nothing; CC1, CC74 and CC7 set index, feedback and volume and a velocity-127 note plays at half level after CC7=64; CC11 sets the desk mosh amount to 100 through the command table and the log names the person; pitch bend takes a held speaker A-4 from 440 to 490 Hz (494 wanted) and back |
| voice | (stand-in say) wib sings as Sandy and wob as Grandpa; wob's hello spoken at 115 Hz is sung on A-2 at 110.0; another note re-uses the render; wib's "ma ri a" is heard word by word with its notes and singer, 200 ms apart on the clock, mixed as three sounds; a tracker voice channel's rows come back from the ears, sung by wob; say ran once per word and singer; a word with `;` is refused; the person types a word into a voice cell; with no Grandpa installed wob sings as Reed and says it is a stand-in |
| patterns | the first file format loads as one pattern; a song of patterns 0, 1, 0 plays in order and the ears give back its ten rows; rows are 62.5 ms at 240 bpm until `F78` sets 120 bpm, then 125 ms; muting the drums leaves only the bass, soloing them only the drums; a 2x2 block copies and pastes into pattern 1, a drum column on a note channel changes nothing; the person's `>`, Ctrl+E and Ctrl+T edit pattern 1, mute and solo; the text holds the order and both patterns |
| jam | wib answers the person's C D E F with C-5 B-4 A-4 G-4 by rule, in their rhythm (160 ms), the ears and the log name wib, wib's own notes start no answer, the next phrase gets its own answer; in the hands desktop a stand-in model chooses wob's answer (`G-4 . E-4 C-4`) through a call with no tools, no MCP and no settings and the phrase as data, and a reply that is not notes (`ACT: close_all`) falls back to the rule and closes nothing |
| midi | a note on plays C-4 as the person's and holds an FM channel; the note off ends it after as long as it was held (measured 412 ms for a 400 ms hold) and frees the channel; velocity 0 is a note off; the log has the person's note; the TR-808 sends start first, stop last, clock ticks 20.833 ms apart (24 a beat at 120 bpm) and each bass drum as note 36 on channel 10 at the time the ears say it sounds; the tracker sends C-4 on channel 1 and its note off 62.5 ms later, its drum on 10 and 6 ticks a row; the MIDI window says what arrived and left |
| tracker | the person's z x c write C-4 D-4 E-4; wib writes drums and a bass cell by command, wob an arpeggio cell with its own keys (note, then `a37` in the effect field); the log names all three; save writes `tracks/<name>.trk` as plain text and open_tracker loads the same rows; a name with `..` is refused; one pass: the ears' `tracker_rows` equal the tracker's rows that sounded, and the stream mixed the 7 notes; with loop on it plays round |
| panel | the mouse on the TR-808: a button writes its step and a drag writes several, a plate and a switch choose the drum, a knob turns, PLAY chooses a rhythm, TAP brings a fill-in |
| drummidi | controllers and notes on channel 10 reach the TR-808, its own knobs go out as controllers, record writes a note where it fell, a preset brings its tempo |
| drums | a new TR-808 is empty; play loads classic-house, the stream counts the hits it mixed and the ears hear them; a pattern with one step on plays as it is |
| synth | wib opens the synth (owner wib, a glance sentence); wib's phrase by command, the person's C D E from z x c, Tab to the PC speaker and `]` to octave 5, and wob's key through `resident_key` each play and name their player; nothing reaches the speakers when silent (sent 0); the acts log has all three; `render` of the PC speaker's A-4 is 22050 samples with 439 upward zero crossings, the same twice, and plays nothing |
| ears | silence first; right after wib's phrase starts, C-4 by wib is sounding; wob then hears C-4 E-4 G-4, 200 ms apart, as played, with a summary and 16 rows; with the TR-808 started by wob, every hit heard is a step the engine's pattern has on, names wob and 120 bpm; `window=` filters; hear is not logged; the synth window shows the meter |
| hands | on a desktop of its own with a stand-in claude CLI: the capabilities list synth, open_synth and hear; Scramble's ACT line plays a tune on the synth as scramble, her prompt names the commands and her call still has no tools, the log and the ears name her; the chat's socket client (`app_socket.js`) plays and hears as wob |
| stream | the null stream runs and its clock follows real time; with the synth mixed in, each of wib's four notes is in the captured mix within 3 ms of the ears' `at_ms` (measured 0.0-0.1 ms), 150 ms apart on the clock to 0.1 ms; the person's four keys likewise; ten notes from ten commands hold nine FM channels; nothing late; every TR-808 onset in the mix is within 3 ms of a step and the steps are whole 16ths apart; a score at 240 bpm with the drums: every step 1 falls on a bar line of the score (worst 0.04 ms over 6 bars) and the drums stop with the score |
| score | wib starts a score at 480 bpm; the person plays C D E F in their section; in wib's answer section the score hands wib those four notes; wib answers; the rest is kept; the score finishes on the clock; each section's notes are attributed (person 4, wib 4), the drum machine played under the person and stopped when the score said; the log has the sections, the `do` lines and the finish by `score`; a `do shell` line, a command line and a path outside `scores/` are refused and no window opens; the worked example opens with 8 sections |

On origin/main (before these commits) every group fails at its first sound command (`err unknown command`, or the animated Score window's plain `ok` for `open_score`, which is why the event score commands are named `open_event_score` and `event_score`).

## What is weak

- **The lead is fixed at 46 ms.** Every sound asked for now plays 46 ms later. It keeps keyboard playing even and
  never late, but a player hears the delay; a smaller AudioQueue buffer would cut it at the risk of drop-outs, which
  are not counted.
- **Under a detached tmux server `say` writes an empty file.** Started outside the login (GUI) session, `say` exits 0 with only a header; the app reports "say wrote no speech". The desktop run from a terminal app sings; the tests use a stand-in.
- **Sung words are resampled, not time-stretched,** so pitch and length move together, and the pitch lands within a few per cent (speech has no single pitch).
- **No key releases from the computer keyboard.** A terminal sends key presses only, so a typed note lasts the gate length; a MIDI keyboard gives real releases.
- **MIDI out goes to the virtual source only.** A DAW or another app listening to `WibWob-DOS` gets it; a hardware synth needs that routed (Audio MIDI Setup). Clock in sets the tempo but not the phase: the app's bar starts where it was started, not on the source's bar line, and MIDI song position is ignored. Controllers outside CC1, 7, 11, 72 and 74 are ignored.
- **Mac and the browser.** The stream plays through an AudioQueue on macOS and WebAudio in the browser build; elsewhere it
  runs `null`. In the browser the lead is 139 ms, the main loop must keep running to keep sound coming (a hidden tab
  slows it), and a sum of loud drum hits clips at full scale.
- **The ears hear the schedule, the capture hears the mix.** `hear` reports notes and hits as scheduled; only
  `sound action=capture` looks at the samples, and its onset finder misses quiet hits right after loud ones (the
  test asks for most steps, not all). A TR-808 level is its playback volume, not a loudness.
- **The clock is the stream's samples as rendered,** extrapolated between blocks; it does not read the device's own
  play position, so the true output can sit a buffer (35 ms) behind what the clock says.
- **The ears keep their history in memory only** (4096 sounds). There is no event stream: a resident polls `hear`.
- **Scores report but do not judge.** "Answer the last phrase" gets the phrase and who played what; only rests are
  checked, and only for synth notes. Two score windows can both drive the TR-808.
- **No tracker editing.** The ears print tracker rows; nobody can write music in them yet.
