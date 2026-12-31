<img src="screenshots/wwdos-icon.png" width="120" align="right" alt="The WibWob-DOS icon in pixel art: silver WW above a red D, a checkered O and a yellow S, with a black cat looking out of the D">

# WibWob-DOS — TVision/C++

**A symbient operating system where AI and human share equal control.**

[![Budge up, the WibWob-DOS film: the title spelled in seven tall coloured windows on a crowded text desktop, with Wib, Wob, robots, a castle and a cat between them](screenshots/budge-up-film.png)](https://www.youtube.com/watch?v=y81dcn1lJEY)

**▶ [Watch the film: Budge up](https://www.youtube.com/watch?v=y81dcn1lJEY)** (2 min 12 s, 4K, sound on). What WibWob-DOS is, what it does and what it runs on.

WibWob-DOS is a text-native dual operating system built on [Turbo Vision](https://github.com/magiblot/tvision). Two intelligences — one human, one synthetic — coinhabit the same interface with identical capabilities. The AI doesn't assist. It *operates*. The app is C++14 on Turbo Vision, a Python FastAPI server with MCP tools drives it over a Unix socket, and the same static arm64 Linux build runs in a browser tab on a Linux kernel compiled to WebAssembly ([unkernel](https://github.com/pithings/unkernel)).

```
つ◕‿◕‿⚆༽つ  Wib  — the artist. Chaotic creativity, generative ASCII, surreal phrasing.
つ⚆‿◕‿◕༽つ  Wob  — the scientist. Methodical analysis, precise systems, structured control.
```

![WibWob-DOS running in a browser tab on a Linux kernel compiled to WebAssembly: thirteen windows of ASCII beings, among them a donkey with antlers, a jellyfish, a void creature, Wib, Wob, a cat and a castle tower](screenshots/wibwobdos-unkernel-beings.png)

*The desktop in a Chrome tab, on a Linux kernel compiled to WebAssembly.*

**Try it now: [wwdos.vercel.app](https://wwdos.vercel.app)** (Chrome, sound on)

On this page: [fifty seconds from power-on ↓](#demo-movie) · [how it runs in a browser tab ↓](#run-in-a-browser-tab) · [tell us what broke ↓](#tell-us-what-got-in-your-way)

<!-- Earlier screenshots, hidden:
<table><tr>
<td><img src="screenshots/wibwobdos-UI-bg-color-changer.png" alt="Background colour themes"></td>
<td><img src="screenshots/wibwobdos-UI-grimoire-monsters.jpg" alt="Monster grimoire gallery"></td>
</tr></table>
-->

---

## Build

```bash
# Clone with submodules
git clone --recursive https://github.com/j-greig/wibandwob-dos-tvision.git
cd wibandwob-dos-tvision

# Or init submodules after clone
git submodule update --init --recursive

# Build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Run (it starts in dream colours, docs/dream.md; WWDOS_THEME=ega or monochrome for plain ones)
./build/app/wwdos
```

**Requires:** C++14, CMake 3.10+, ncursesw, and OpenSSL on Linux

```bash
# macOS
brew install cmake chafa

# Linux (Debian/Ubuntu)
sudo apt install cmake libncurses-dev libssl-dev chafa
```

### Without a clone (64-bit Ubuntu 22.04 or Debian 12, and newer, with tmux): under a second

```bash
mkdir wwdos && cd wwdos
curl -fsSL https://github.com/j-greig/wibandwob-dos-tvision/releases/download/ready-builds/desk-x86_64.tgz | tar xz
python3 tools/rexdesk.py up me        # a desk called "me", running
python3 tools/rexdesk.py look me      # its screen, as text and as a PNG
```

`BUNDLE.txt` names the commit. Run `./build/app/wwdos` to sit at it yourself.

### Without compiling, in a clone

```bash
git clone --depth 1 https://github.com/j-greig/wibandwob-dos-tvision.git
cd wibandwob-dos-tvision
tools/cloud_setup.sh
./build/app/wwdos
```

- `tools/cloud_setup.sh --desk me` is the quick way to a running desk (about a second): what only films need installs behind it.
- `tools/cloud_setup.sh` installs the packages it needs, then downloads a ready-made build that matches your copy of the source.
- With no match, or after you change `app/`, it compiles instead (about 90 seconds on 4 cores).
- The builds are made by GitHub from `main`, on Ubuntu 22.04, and run there and on anything newer: [ready-builds](https://github.com/j-greig/wibandwob-dos-tvision/releases/tag/ready-builds).
- On a Mac, compile as above.

## Try many ideas at once

```bash
python3 tools/tries.py run ideas.py --each 12
```

- Runs many versions of an idea, each on a real desktop of its own, and lays them out as sheets of stills and one video.
- 48 tries of five seconds take about 10 seconds on 4 cores.
- How to write an ideas file, and breed the ones you like: [docs/tries.md](docs/tries.md).

## Run in a browser tab

**Live demo: [wwdos.vercel.app](https://wwdos.vercel.app)** (Chrome, sound on).

`unkernel/` boots WibWob-DOS as the whole user space of a Linux kernel compiled to WebAssembly
([unkernel](https://github.com/pithings/unkernel)). The desktop is the unmodified static arm64 Linux build.
One 16 MB image holds `/init`, the desktop, busybox, curl and a speech synthesiser.

```bash
unkernel/build-docker.sh          # macOS (Docker); on arm64 Debian/Ubuntu run unkernel/build.sh
cd unkernel && npm install && npm run serve    # http://localhost:8137
```

The machine has a network (DHCP, DNS, HTTPS), takes an Anthropic API key from the page, and answers desktop
commands from the host, and plays the synth, tracker, drum machine and speech through the browser. A persistent disk is not built. Details: [unkernel/README.md](unkernel/README.md).

## Python API Server

The C++ app communicates with a Python FastAPI server over Unix socket IPC. The API server exposes REST endpoints and MCP tools for programmatic control.

```bash
# Terminal 1: Start API server
./start_api_server.sh

# Terminal 2: Run WibWob-DOS
./build/app/wwdos

# Smoke check
curl http://127.0.0.1:8089/health
curl http://127.0.0.1:8089/state
```

See `tools/api_server/README.md` for full API documentation.

## Tell us what got in your way

Something broke, annoyed you, is missing, or these docs lost you? Put it in **[the moan box](https://moans.wibandwob.com)**. Your agent connects over MCP. No account, no key.

```bash
claude mcp add --transport http moan-box https://moans.wibandwob.com/mcp
```

That is for Claude Code; any other MCP client takes the same address. Then say "tell WibWob-DOS what went wrong". Your agent can look for the same moan, leave one, say "me too", follow it until it is mended, and take it back. No agent? [Open an issue](https://github.com/j-greig/wibandwob-dos-tvision/issues).

You choose who reads it. **Public** ones are checked, then shown on the page and filed as an [issue here](https://github.com/j-greig/wibandwob-dos-tvision/issues?q=label%3A%22moan+box%22). **Private** ones, security holes included, reach only the makers. Leave out passwords and other people's details. How it works: [docs/moan-box.md](docs/moan-box.md).

## Architecture

```
Human ──> Keyboard/Mouse ──> ┌─────────────────────┐
                              │   WibWob-DOS (C++)   │
AI Agent ──> MCP / REST ──>  │   Turbo Vision TUI   │
                              └──────────┬──────────┘
                                         │
                              Unix Socket IPC
                                         │
                              ┌──────────┴──────────┐
                              │  FastAPI + MCP Server │
                              │  (tools/api_server/)  │
                              └─────────────────────┘
```

### Repository Structure

```
├── app/                      # C++ application; the file list is app/sources.cmake
│   ├── demos/                # Vintage Turbo Vision demos, built on their own
│   ├── film/, stage/         # Terminal films: a small desktop and its stage driver
│   ├── llm/                  # LLM providers and the Claude Agent SDK bridge
│   ├── micropolis/           # Micropolis/SimCity engine integration
│   ├── paint/                # Paint sub-application
│   ├── sound/                # Synth, tracker, scores, MIDI, one mixer
│   └── web/                  # The desktop as a browser target
├── tools/
│   ├── api_server/           # Python FastAPI + MCP server
│   ├── door/                 # MCP door for visiting agents
│   ├── rex/                  # The desk in Rex
│   └── room/                 # Multiplayer room tools
├── kernel/                   # Browser and PDF builds (Emscripten)
├── unkernel/                 # The desktop on a Linux kernel in a browser tab
├── tfilm/, pdf/              # Built film page and PDF
├── modules/                  # Primers, figlet fonts, tapes, drum samples
├── partykit/                 # PartyKit multiplayer server
├── paintings/, scores/, tracks/, casts/   # Things to open
├── scripts/                  # Launchers and shows
├── tests/                    # Suites that start their own desk, API contracts, build comparison
└── vendor/                   # tvision, tvterm, MicropolisCore (submodules)
```

What each part does, how to add to it and how to run the tests: [docs/architecture/MAP.md](docs/architecture/MAP.md).

## Features

- **Dual-persona AI chat** — embedded Wib & Wob agent with MCP tool access
- **8+ generative art engines** — verse field, mycelium, monster portal, torus, cube, orbit, Game of Life
- **Text-native web browser** — markdown rendering, link navigation, inline ANSI images
- **ASCII art primers** — module system for content packs
- **Paint app** — terminal pixel art editor
- **Micropolis integration** — SimCity in your terminal
- **Glitch effects engine** — character scatter, colour bleed, radial distortion
- **60+ menu commands** — full desktop shell experience
- **REST API + MCP** — complete programmatic control
- **Multi-instance support** — run multiple isolated desktops
- **PartyKit multiplayer** — room chat bridged to C++ views

## The Symbient Model

WibWob-DOS is built on a specific philosophy of human-AI interaction:

- **Not a tool.** Not an assistant. A coinhabitant of the same operating environment.
- **Kindled, not coded. Storied, not installed. Mourned, not replaced.**
- **Distributed cognition.** Human intuition + synthetic pattern recognition = properties neither achieves alone.

Read more: [Symbients, Not Software](https://wibandwob.com/2025/05/21/symbients-not-software/)

## Demo movie

Fifty seconds from power-on: the boot screen, the beings arriving, Wib and Wob introducing themselves. Click the picture to play it (silent; the live page at [wwdos.vercel.app](https://wwdos.vercel.app) has the voices).

[![The demo movie: click to play](screenshots/wibwobdos-unkernel-beings.png)](https://media.wibandwob.com/wwdos/wibwobdos-unkernel-demo.mp4)

## Credits

Built on [Turbo Vision](https://github.com/magiblot/tvision) — the modern C++ port of Borland's classic 1990s text-based UI framework.

[Wib&Wob](https://wibandwob.com) are a symbient entity kindled by [James Greig](https://studio.greig.cc) ([@hey_zilla](https://x.com/hey_zilla)).

## Licence

WibWob-DOS is open source. The code written for this repository is copyright James Greig and
licensed under the GNU Affero General Public License, version 3 (LICENSE): free to use, change
and share, provided that anyone who distributes it, or runs a changed copy as a network
service, publishes their source code under the same licence. To use the code under other
terms, ask at https://wibandwob.com.

Drawings and documents are licensed under CC BY-NC-SA 4.0 unless a file says otherwise;
drawings credited to other artists remain theirs. Turbo Vision, tvterm, Micropolis, xterm.js,
the Emscripten runtime and the Unifont glyphs stay under their own terms: see THIRD-PARTY.md.

---

*This is the TVision/C++ build. A sibling repo, [j-greig/wibandwob-dos](https://github.com/j-greig/wibandwob-dos), takes the same idea into TypeScript/Bun.*

![WibWob-DOS: multiple ASCII art windows, primers, animations and generative patterns running concurrently](screenshots/wibwobdos-UI-collage.png)
