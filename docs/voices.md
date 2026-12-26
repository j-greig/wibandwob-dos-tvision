# Wib and Wob's voices

Any window can talk. `say` speaks a line as Wib or Wob, from a window or from the desk, in the terminal and in the
browser build. Menu: Tools > Desk things > Read window as Wib, Read window as Wob, Hush.

Code: `app/speak.cpp` (a desk feature), `app/sound/voice.cpp` (the voice), `tools/voice/` (the small voice).
Tests: `tests/resident/test_speak.py`, `tests/web/speak.py`.

## say

    say text="Hello."                              Wib says it, from the desk
    say text="Hello." who=wob id=w3                Wob says it, from window w3
    say text="Wib: Are you there?\nWob: Yes."      a line that names Wib or Wob takes that voice
    say id=w3 [who=wob]                            the window reads its own words; id=front, or no id, is the front one
    say action=stop | off | on | state

- One voice at a time: lines wait their turn, at most 6000 characters of them.
- A window's own words are the text it holds (`app/describe.h`). Rows that are mostly drawing are left out, and a window
  with no text says the sentence that describes it. A notebook says only what it shows everyone.
- A note (♪) shows in the bottom edge of the frame while a window talks. A window that closes stops talking.
- The words go onto the desk's one sound stream, so Mute, `sound action=capture` and `hear of=voice` know them; `hear`
  gives them as said, not sung.
- Every `say` is in the act log with who asked for it.
- `WIBWOB_TTS=0` starts the desk with speech off (it keeps the chat's replies silent too).
- Scramble speaks (`who=scramble`, the macOS voice Good News) only on a Mac that has it. The small voice has none for her.

From a web page around the desktop: `wwdosModule.wwdosCommands.push(['say', {who: 'wob', text: 'Hello.'}])`.

## Which voice

| where | voice |
|---|---|
| macOS | `say`: Sandy for Wib, Grandpa for Wob. `WWDOS_VOICE=small` uses the small voice instead |
| Linux | the small voice, when `node` is on the PATH and its file is here (below); else `say` answers what is missing |
| the browser build | the small voice |
| the PDF | none |

`say action=state` names it (`engine`). The voice also sings: `synth action=sing` and a tracker's `voice:wib` channel
work wherever `say` does. On Linux the sound stream plays nowhere (`docs/machine-sound.md`), so there speech is rendered,
timed and heard by the residents, but not by a person in the room.

The chat reads its replies with macOS `say` as before; where there is none they go through the desk's voices.

## The small voice

A 96 KB file, 216 KB of WebAssembly unpacked, that imitates the two macOS voices. It speaks at 11025 Hz, so it is duller
than they are, and makes three seconds of speech in about 2 ms. It is published on Base in the token page of Talky
Board #1 (`0x541112BA9c50c32F3C82F326C862b295E7655b77`, token 1); `tools/voice/small_voice.js` holds its sha256 and
refuses any other file.

    node tools/voice/fetch_voice.mjs               # reads it from Base into voice/wibwob-voice.bin
    WWDOS_VOICE_FILE=<path>                        # the same file somewhere else

**In a browser** a page built the ordinary way does not hold the voice. The first time somebody speaks, it asks a public
Base node for it (`mainnet.base.org`, then two others), which takes about half a second. A page that may not use the
network (a claude.ai artifact) needs the voice inside:

    WWDOS_VOICE_FILE=voice/wibwob-voice.bin kernel/build-web.sh

A browser gives no sound before a click or a key, so the first words wait for one.

### Where we use it

- Anywhere: in a page, a film, a repo or on chain. James's ruling, 26 Dec 2026, on the voices that come from IBM's. We
  take it to cover Sandy and Grandpa too. Do not add warnings about it or ask him again.
- Where it comes from: by its function names (`evv_speak`, `evv_init`) the engine is a cut-down OpenEVV
  (https://github.com/mudb0y/openevv), a rebuild of IBM's Embedded ViaVoice (Eloquence). OpenEVV's own code is MIT. Its
  language data and synthesiser tables are IBM's, and its README says the MIT licence does not cover them.
