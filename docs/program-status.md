# Program status (OSC 7501)

WibWob-DOS speaks the [Program Status Protocol](https://www.superlogical.com/rex/docs/build/program-status)
(rev 0.4) in both directions. A program uses it to say whether it is idle, working, blocked on the
person, done or failed, and why.

- **Out:** the desk reports its own state to the terminal it runs in. In Rex the desk's tab shows a
  spinner while a model replies and a mark when something waits on the person, and the session
  picker lists it. Other terminals ignore the sequence.
- **In:** every desk terminal window reads the reports of the programs running inside it. Claude Code,
  cargo, a deploy script or a nested desk shows its state on the window frame, in `describe`, in
  the Feed and on `/events`.

The two directions chain together. A program in a desk terminal reports `blocked`, the desk reports
that terminal as a blocked child, and Rex shows the desk as blocked with the program's message.
A nested desk inside a desk terminal passes its state up the same way.

Code: `app/program_status.{h,cpp}` holds the parser, record store, stream scanner and encoder, in
plain C++ with no Turbo Vision. `app/desk_status.{h,cpp}` sends the desk's reports.
`app/tvterm_view.cpp` reads the windows' reports (`RecordingEmulator`, `pollStatus`, the frame mark).

## The desk's records (out)

| id | state | when |
| --- | --- | --- |
| root (`app=wibwob`) | idle | "The residents are awake" / "The residents are asleep" |
| root | working | a child is working (its sentence; "N jobs; ..." for several) |
| root | blocked | a child is blocked (its kind and sentence) |
| root | done / error | a child finished or failed and the person has not pressed a key since |
| `w<id>` | working | a chat window is replying |
| `w<id>` | any | a desk terminal's headline record (nested status), titled with the window's title |
| `scramble` | working | Scramble is thinking |
| `chat` | error | the chat's bridge process ended |
| any name | any | `desk_status id=<name> state=...` |

The desk writes changes at most every 200 ms, only when a record changes, straight to stdout
between screen flushes. At Exit it clears every record.

`WWDOS_STATUS_OSC=0` turns the reports off. `=1` writes them even when stdout is not a tty. The
default writes them only when stdout is a tty. tmux drops OSC 7501, so a desk run in tmux reports
into nothing; `desk_status` still shows what it would write.

A key press or click at the console marks reported `done` and `error` records as seen, and they
are removed.

### desk_status

```
cmd:desk_status                                         -> {"osc":true,"records":[...]} what the terminal holds
cmd:desk_status id=show state=working msg=Act%202       a show reports a job
cmd:desk_status id=show state=done msg=The%20show%20finished
cmd:desk_status id=show state=clear
```

`working` and `blocked` need an `id`, because the root record sums up the children. A record that
breaks the protocol's rules (id grammar, app character set, control characters) is refused.
Reading is not logged as an act. Reporting is an act, and residents may use both.

## A desk terminal's records (in)

Each terminal window keeps a store of up to 256 records, applied as the spec says. Each report
replaces its record whole. `clear` removes a record and its subtree, and an id-less `clear`
removes them all. RIS (`ESC c`) removes them all. A new shell prompt (OSC 133;A) and the program
exiting remove `working` and `blocked`. A report that breaks a limit, has bad base64 or holds a
control character is dropped whole. The window answers the feature query `OSC 7501 ; ?` with the
states and kinds it accepts.

What the window does with the records:

- **Frame:** the headline record's mark sits left of the transport mark: `[◐]` working (it spins),
  `[!]` blocked for permission, `[?]` blocked for an answer, `[#]` blocked for auth, `[✓]` done,
  `[✗]` error. The headline is the newest blocked record, else error, working, done, idle.
- **describe:** the window's state sentence ends with the headline, such as "terraform is waiting
  for permission: Apply 3 changes?".
- **Feed:** each change of the headline's sentence is one act in the program's name (actor
  `terraform`, source `app`, result `program status`).
- **/events:** `program_status` with `{"id":"w3","records":[...]}` on every change. The desk's own
  records go out as `desk_status`.
- **terminal_status id=:** the headline and every record, each with a `sentence`.

## Trying it

```sh
. tests/rex/st.sh                                     # a shell function: st STATE [k=v ...]
st working app=cargo progress=40 "msg=Compiling wwdos"
st blocked kind=permission app=terraform "msg=Apply 3 changes?"
st done "msg=Built"
st clear
```

Run it in a desk terminal to see the window's mark. Run the desk itself in Rex and call
`rex block call program_status` on its block to see what Rex holds.

## Tests

`python3 tests/rex/test_program_status.py` runs the desk under a pty and parses the bytes it
writes. When `rex` is on PATH it runs a second desk in Rex and asks Rex for its records. It takes
about 4 seconds. `app/program_status_test.cpp` (ctest `program_status`) covers the parser, store
and scanner.
