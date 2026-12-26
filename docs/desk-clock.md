# The desk's one clock

Everything on the desk that moves by itself asks one clock what time it is: timers, pictures, sprites, weather, the sun,
tapes, sleep, `desk_record`. So the whole desk can be stopped, slowed, stepped a frame at a time, and made to do the same
thing twice.

| command | what |
|---|---|
| `desk_clock` | `{"rate":1,"ms":...,"wall":"2026-12-26T03:00:02","catching":0,"seeded":false}` |
| `desk_clock rate=0.25` | the pace: 1 is real time, 0 stops, 16 is the most |
| `desk_clock wall=03:00` | the desk's time of day (or `2026-12-26T03:00`): the garden, the door, the house, the night shift |
| `desk_clock seed=7` | chance falls the same way each time |
| `desk_clock catch=4000 over=2000` | gains 4 s on the way through the next 2, so two desks can fall in step; `catch=-500` loses. It never goes back |
| `desk_clock rate=0 hands=1` | the desk stands still and pointers and gliding windows go on (`docs/desk-glide.md`) |
| `desk_step ms=40 file=PATH` | move everything on by 40 ms, then write the cells it shows, as `desk_frame` does |
| `desk_step ms=40 hands=1` | only the hands move |
| `later ms=3000 line=<any command>` | run it when the clock is 3 seconds on (`docs/desk-ahead.md`) |

At the start: `WWDOS_RATE=0`, `WWDOS_SEED=7`.

## Filming with it

Start with `WWDOS_RATE=0 WWDOS_SEED=7`, open what you like, then one `desk_step ms=40 file=` for each frame. A frame takes as
long as it needs and none is lost. Two desks with the same seed and the same commands give the same frames, so a
film can be cut in parts and every part filmed at once. `tools/deskstep.py` does both,
and `tools/film.py` (`docs/film-kit.md`) is the short way to a whole film.

## Several desks, each with its own time

`tools/deskwall.py` puts any number of stepped desks side by side as one picture. `wall.behind(3, 4000)` leaves the fourth
four seconds behind, `wall.step(rates=[1, .25, 0, 8])` gives each its own pace, and `wall.agree(over=2000)` lets them fall in
step. Needs numpy, numba, pillow.

## What it does not own

- Programs in terminals, models, sockets, the residents' key queue: real time.
- Stamps on records that are kept (the notebook, saved workspaces): the world's date.
- A desk with a running speaker goes over to this clock the first time it is changed. The beat slows; the pitch does not.
- The TR-808's own dice, `board` ids and `crossing` ids are not seeded.

## In the code

`ww::Clock` (`app/desk_clock.h`) stands where `std::chrono::steady_clock` would; `ww::wallTime()` for the time of day,
`ww::dice()` to seed a generator. A new feature that moves uses them, or it goes on moving while the desk is stopped.

Tests: `tests/resident/test_desk_clock.py` (about 4 s), `tests/resident/test_deskwall.py` (about 3 s, needs numpy, numba, pillow).
