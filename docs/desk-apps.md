# Desk apps

Tools > Desk things > **Make an app...** asks what it should do. "A timer for tea, 4 minutes" is a tea timer with a
cup on it. Nothing is compiled, no key is needed, and it is there again tomorrow with what you left in it.

An app is a text file of a few lines in `WWDOS_HOME/APPS/NAME.app`. `app_language` prints the whole language on one
page, with an example; it is `deskapp::language()`, and is also what a larger model is told.

    app Tea timer
    can sound
    keep minutes = 4
    let left = 0
    big {mmss(left)}
    meter left of minutes * 60
    button Start : left = minutes * 60
    every 1 if left > 0 : left = left - 1; ring if left == 0

Big buttons: `button Play as big slab arrow : playing = 1`. Styles: `small push key window line slab block sign` (4 to 12 rows
tall); too wide for the window, one becomes `push`, then `small`, then plain. Drawing: `app/big_button.cpp`; letters:
`tools/big_letters.py`.

Colours, boxes, rows, menus, tables, moving drawings and maps to walk in are on the same page. How an agent makes a whole
screen from a description, with six tools: `docs/screens.md`.

| command | what |
|---|---|
| `new_app about= [called= open=0 mind=1]` | make one from a sentence. `matched:false` with a `note`: nothing here fits it, and it is a page for notes |
| `open_app called=` | open it; without a name, the shelf |
| `app_list`, `app_read`, `app_state` | what there is, its text, what it holds now |
| `app_write text= [called=]` | write one, or change your own; an open window changes at once and goes on: values, lists, maps and timers whose own line is the same keep what they have, so a running clock loses no time. `fresh=1` begins again. With mistakes in it nothing is written, and the answer has every one, up to eight |
| `app_press what=`, `app_set what= to=` | use one from outside |
| `app_import path=`, `app_export path=` | give one away, take one in |

## From a sentence

`desk_app_make.cpp` knows fifteen shapes (timer, pomodoro, stopwatch, cards, oracle, pick, bill, convert, breathe,
tracker, count, list, buttons, clock, and a jotter for the rest) and fills them with the sentence's words and numbers.
It is the same on every desk, the browser's too. When it knows no shape and a larger model is there (`app/mind.h`), the
jotter opens at once and the model's app replaces it when it comes, unless somebody has changed it. An app with a
mistake goes back once, with the mistake.

## What an app may do

There are no loops, files, waits or network in the language, so an app always ends its turn. It reaches the desk only
through `run COMMAND`, eight at once at most, and the label says how far: `can desk`, `can sound`, `can note`
(`app/command_scope.cpp`). Nothing lets an app past the desk: no programs, no paths, no model, no other desk.

An app that came from somebody (a visitor, a resident, a file) carries `from NAME`. It may arrange windows, but before
it is heard or leaves words, a row at its foot asks, and only the person's own Y counts. If its text changes it asks
again. Nobody can write over an app that is somebody else's: theirs gets the next free name.

Tests: `tests/resident/test_desk_app.py`.
