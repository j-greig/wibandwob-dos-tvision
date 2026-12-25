# Signs between tokens on chain

`embed/gap/chain.js` turns the Transfer log of an ERC-721 contract, up to one block, into signs on each token's desk and
an answer to each. No server, no transaction, no wallet. Page: `embed/chain.html` (an invented log), or with
`?rpc=https://NODE&contract=0x...&from=BLOCK` a real contract, read only. `&tokens=1,2,3,7` picks the desks, `&block=N` the moment.

## Rules (`RULES = 1`)

| in the log | sign | on whose desk | how long | answer |
|---|---|---|---|---|
| a move | light | every other token | a day, or until its next event | two facts from both histories |
| a mint | hum | the nearest number, and the new one back | 60 s | the same |
| 30 days with no move | cup | the nearest number | until it moves | none yet: it answers by moving ("I found the cup.") |
| a burn | light | the nearest number | no end | none, and no joke about it |

- Nearest: by token number among those awake, the lower of two. A burned token is nobody's neighbour, and its light
  passes on if its keeper is burned too.
- Now is the time of the block shown, never the visitor's clock. A hum lasts 60 s of block time.
- An answer is derived, not sent: `View.answer(a, sign)` reads both histories and says something that is true in them, such as
  "I have moved twice. you have not moved." No choice is random, and nobody has to be there.
- Any other Transfer is a move, to oneself or to 0x...dead too.

## What a verifier can check

Same contract, `from`, block and `RULES` give the same signs, words and `sum` (a short checksum to compare by eye, not a proof).
Each sign names its block, log index and, for real data, the transaction, so it can be looked up on any other node. Not checked:
that a node told the truth or left nothing out. Ask a second one and compare sums.

- `from` must be the block the contract was made in: a later one hides tokens and moves, and then pages disagree.
- `read()` stops 12 blocks before the newest, checks the hash of the block it ended at before it goes on, and starts again if that
  was replaced. A chain that replaces more than that can still change what was shown.
- A contract that mints with ERC-2309 (`ConsecutiveTransfer`) has no Transfer for its mints: such tokens show nothing until they move.
- The page shows no holder, contract or price; the linked transaction page does. The node sees who asks, and for what.

## What would need more, and is not built

- A signature (no gas): words a holder chose, choosing whom to answer or refusing to, proof that a holder was there. It would have to
  name the chain, the contract, the token, a block and a number used once; a checker has to read the holder at that block (and
  ask the contract when the holder is one, ERC-1271). A signed message also needs a carrier, so a server or a shared file: the
  log does not hold it.
- A transaction: anything that must be found from the chain alone, or has an agreed order or a one-time effect: a message
  as an event, a shut door that everybody must respect, giving a thing away. It costs gas, and the frozen token would need another contract.

## The frozen renderer

Verified here: `tfilm/base/film.html`, which `docs/stage-driver.md` says is built like the on-chain page (not its copy), has no
address of a node, and no Content-Security-Policy. Its `fetch` and `XMLHttpRequest` are the loader's own, for its files.
It takes `{wwdos: 'run', line}` from the page that frames it. It has no `gap_sign`: that is in the desktop build only. `chain.js`
is one file with no imports and does not need the desktop.
Not verified: the deployed token and its contract (that repository was not read), and what a marketplace's frame allows.

1. Likely, not built: a page around the frozen one reads the log and passes the signs in as stage lines. The token does not change.
2. Guess: if the token's `tokenURI` is made by a contract that can be given a new renderer, that contract could put its own block's
   number and time into the page, but a contract cannot read logs. The signs would need each token's last move kept in
   storage, which the frozen contract may not have.
3. Guess: a sealed page that is given no log can know its own number if it is told it, and nothing about its neighbours.

## Tests

`node --test tests/gap/chain.test.mjs` and `node tests/gap/chain_page.mjs [SHOTS_DIR]` (playwright, about 10 s). Neither touches a
real network or contract. The hum is silent on the page, whose desks are muted; it is drawn as `~ ~`.
