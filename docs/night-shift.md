# The night shift

Jobs the desk does at a set time when nobody is at it, and a changelog that is there when you come back. Tools > Desk things > Night shift,
or `open_night`: **T** tidies every night, **C** looks everything over, **A** puts down an idea for an app, **Del** takes a job off, **Enter** shows what
was made.

| job | what it does |
|---|---|
| `tidy days=60` | puts away apps and tapes nobody used (`docs/find.md`); nothing is deleted |
| `check` | reads every app and tape on the shelves, then runs your own check |
| `app a game about a moth` | makes an app of a sentence (`docs/desk-apps.md`), once |
| `do board_post text=good%20morning` | a command of the desk |

    night action=add at=03:00 what="tidy days=60" every=1      night action=drop n=1      night action=now      night_state

- **When.** At that time, once there has been no key and no mouse for five minutes, or an hour later anyway. A desk that was closed does what it
  missed at the next start. Nothing is done twice.
- **What it may do.** The same as an app from elsewhere at most: `look`, `note`, `desk` and `sound` commands (`app/command_scope.h`), never a program, a
  file by path or the network.
- **Your own check** is one program, and only the environment names it: `WWDOS_NIGHT_CHECK="cd ~/Repos/x && ./test.sh"`. It runs beside the desk;
  its last line goes in the changelog and all of it in `NIGHTCHECK.TXT`.
- **Telling.** The window opens with the first key after a night with news, or at the start, and does not take the keys. Everything stays in
  `CHANGELOG.TXT`, which F9 finds.

The jobs are lines in `NIGHT.TXT` in `WWDOS_HOME` and may be written by hand. Source: `app/night_shift.cpp`. Test: `tests/resident/test_night_shift.py`.
