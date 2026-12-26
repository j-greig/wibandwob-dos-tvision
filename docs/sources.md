# State from outside

A desk can be told what happens elsewhere. Whoever tells it is a *source*: a clock, a tape, a neighbour, a chain nobody has deployed, a real
node. A desk cannot tell them apart, and does not know what a blockchain is.

    { t: 'event', what: 'room', of: '3', value: '02050300', at: 1766714400, n: 7 }        from embed/gap/wire.js
    outside from=house what=room of=3 value=02050300 at=1766714400 n=7                    the same as a desk command

`at` is in seconds, `n` goes up by one for each source, and a desk hears each number once. `what=again` takes back all that source has said (a block was
replaced); the rest comes again after it. An event is something that happened, never something to do.

    node tools/gap/source.mjs --clock 60 /tmp/wwdos.sock                      a tick each minute
    node tools/gap/source.mjs --tape FILE --speed 2 /tmp/wwdos.sock           a tape's marks and acts, as they fell
    node tools/gap/source.mjs --house invented --once /tmp/wwdos.sock         twelve houses nobody has sold (docs/house.md)
    node tools/gap/source.mjs --house RPC CONTRACT FROM_BLOCK SOCKET...       the same from a node

What a desk does with one:

- It lands on the tape and in the act log, like any command.
- It sets a shared value of that name, so a wire follows it: `wire key=beat to=tr808 run="tr808 action=tempo bpm={}"`.
- C++ reads `outside::heard("house")` (`app/outside.h`): everything one source told, in order.

`outside_state` lists the sources and the last five things each told.

**A new source** is a function in `embed/gap/sources.js` that answers with the events since it was last asked. **A new contract** is a file like
`embed/gap/house.js`: its topics, and what one log means. The invented chain is not another adapter: `node(logs)` answers the questions a node
is asked, so invented and real are read by the same lines, and the tests of one are the tests of the other. Nothing here can sign, send or spend.

Tests: `node --test tests/gap/sources.test.mjs`, `python3 tests/gap/house.py`, `npm test` in `contracts/`.
