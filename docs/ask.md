# Asking in a sentence

**F9**, then what you want: *open two editors side by side*, *close everything but Notes*, *let it rain*. When the words ask for something to be done
the first line of the box says what that would be, in words and as a program. Enter does it. Nothing happens before Enter.

    ask text="open a cube on the left and a torus on the right"
    ask_plan text=...            what that would be, and how sure it is (0 to 1); does nothing
    ask_do program='open $a cube ; fill $a left'

It works in every build, the terminal, the page and the PDF, with no key, no network and no other program: the model is 600 KB inside the desk and takes
about 10 ms in a terminal and a tenth of a second in a page.

## How

1. **A sentence becomes a program.** `app/nano/model.cpp` runs a small transformer. Each word it writes is either one of the language or a word of
   the sentence it points at, so names and numbers come through as they were typed. `app/nano/grammar.cpp` lets only what makes a program through.
2. **The program is done** by `app/ask.cpp` with the desk's own commands, as whoever asked: it is in the act log and on the tape, and `undo` takes back a
   move. The model says which windows, which words and which arrangement; the desk works out where.
3. **Several sentences** are several programs, each made and done in turn, when the parts are surer than the whole or the whole left one out.
4. **When it cannot**, it says why ("there is no window called notes") and stops there. What was done before that stays.

A window named in the sentence is looked for by its title, then by a title that has it in it, then by one with all its words.

## The language

| | |
|---|---|
| `open $a TYPE title " Plan "` | also `picture $a " owl "`, `app $a " a timer for tea "` |
| `write` `replace` `figlet` `reverse` `copy` | words in a text window, `/` for a new line |
| `layout $a $b \| $c`, `layout in left ...` | rows of windows; `tile`, `cascade` |
| `fill` `put` `size` `move` | `fill $a topleft`, `size $a 40 =` |
| `grow` `shrink` | `grow [ title " castle " ]`, `shrink [ front ] wide`: "make the castle bigger", "widen it". Read without the model, and only for windows that are there |
| `close` `keep` `focus` | `keep` closes everything else |
| `search` `post` `say` `send` `later` `record` `weather` `undo` | the other things a desk does |

A window is `$a` to `$h`, or `[ title " Notes " ]`, `[ type life ]`, `[ front ]`, `[ all ]`, `[ text ]`, `[ narrower 40 ]`, `[ wider 40 ]`.
The table is in one place, `tools/local_agent/nano/grammar.py`; the model file carries it, and the desk reads it from there.

## How good it is

Judged by what is on a live desk afterwards: 94 of 107 set requests done right (88%), and 68 of 76 rewordings written by hand (89%). A sentence takes about 4 ms
in the terminal and 60 ms in the page. The thirteen plain things people try first (`PLAIN` in the test) must all be right.

It is small. It is good at opening, arranging and closing; it misses in long requests with four or more windows, and it does not hold a conversation.
A pass from `docs/agent-api.md` may ask for a plan, and not have it done.

Training: `tools/local_agent/nano/README.md`. Tests: `tests/resident/test_ask.py` (about 20 s), `node tests/web/ask.mjs`.
