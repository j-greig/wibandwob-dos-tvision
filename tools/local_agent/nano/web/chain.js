// Block mode of the demo page: read an Ethereum block from a public RPC (no key), turn what is in it into
// English requests, and hand each request to the same model and desk as a typed one (submit() in demo.js).
//
// What the block decides:
//   how full it is (gas used / gas limit)  -> an empty, calm, filled or crowded desk
//   the block hash bytes                   -> which window types open
//   base fee                               -> HEAVY written large when gas is over 2 gwei
//   words in transaction data (UTF-8 text) -> that word written large in an editor
//   the most called contract method        -> its name written in an editor (4-byte table below)
//   every method name, message word, contract creation, plain ETH send -> artworks (artPlan below): each word
//     picks a Wib&Wob primer or a jgs piece through pictures.js, run as `picture` statements on the same desk

const RPC = "https://ethereum-rpc.publicnode.com";
const SPOKEN = ["cube", "gradient", "life", "orbit", "test pattern", "verse", "paint"];
const METHODS = {   // common 4-byte selectors -> method names (from the public 4byte directory)
  a9059cbb: "transfer", "095ea7b3": "approve", "23b872dd": "transferFrom", "3593564c": "execute",
  "38ed1739": "swapExactTokensForTokens", "7ff36ab5": "swapExactETHForTokens", "18cbafe5": "swapExactTokensForETH",
  "5ae401dc": "multicall", ac9650d8: "multicall", "1249c58b": "mint", a0712d68: "mint", "40c10f19": "mint",
  d0e30db0: "deposit", "2e1a7d4d": "withdraw", "3ccfd60b": "withdraw", b6f9de95: "swapExactETHForTokensSupportingFee",
  "791ac947": "swapExactTokensForETHSupportingFee", "0x": "send", "12aa3caf": "swap", "0502b1c5": "unoswap",
  e9ae5c53: "execute", "6a761202": "execTransaction", "1fad948c": "handleOps", "765e827f": "handleOps",
  "8803dbee": "swapTokensForExactTokens", "4a25d94a": "swapTokensForExactETH", fb3bdb41: "swapETHForExactTokens",
  "42842e0e": "safeTransferFrom", b88d4fde: "safeTransferFrom", a22cb465: "setApprovalForAll", "2c65169e": "claim",
  "4e71d92d": "claim", "379607f5": "claim", b1dc65a4: "transmit", c9807539: "transmit", "6af479b2": "sellToUniswap",
  "0162e2d0": "swapETHForExactTokens", "9871efa4": "unxswapByOrderId", "83800a8e": "unxswapByOrderId",
};

async function rpc(method, params) {
  const r = await fetch(RPC, { method: "POST", headers: { "content-type": "application/json" },
    body: JSON.stringify({ jsonrpc: "2.0", id: 1, method, params }) });
  const j = await r.json();
  if (j.error) throw new Error(j.error.message);
  return j.result;
}

function wordsIn(hex) {   // words from calldata that is mostly readable text (an on-chain message), not ABI data
  const b = (hex.replace(/^0x/, "").match(/../g) || []).map((x) => parseInt(x, 16));
  if (b.length < 8) return [];
  const readable = b.filter((x) => (x >= 32 && x < 127) || x === 10).length;
  if (readable / b.length < 0.6) return [];
  const s = new TextDecoder("utf-8", { fatal: false }).decode(new Uint8Array(b));
  return (s.match(/[A-Za-z]{3,12}/g) || []).filter((w) => /[aeiouy]/i.test(w));
}

function readBlock(blk) {
  const txs = blk.transactions || [];
  const fullness = parseInt(blk.gasUsed, 16) / parseInt(blk.gasLimit, 16);
  const gwei = parseInt(blk.baseFeePerGas || "0x0", 16) / 1e9;
  const counts = {}, words = {};
  let creates = 0, sends = 0;
  for (const t of txs) {
    if (!t.to) creates++;
    else if (!t.input || t.input === "0x") sends++;
    const sel = t.input && t.input.length >= 10 ? t.input.slice(2, 10) : "0x";
    const name = METHODS[sel];
    if (name) counts[name] = (counts[name] || 0) + 1;
    for (const w of wordsIn(t.input || "")) words[w.toLowerCase()] = (words[w.toLowerCase()] || 0) + 1;
  }
  const top = Object.entries(counts).sort((a, b) => b[1] - a[1]);
  // a word that turns up once is a message; ones repeated across many transactions are token names, ABI noise
  const said = Object.entries(words).filter(([w, n]) => n <= 2).map(([w]) => w);
  const h = blk.hash.slice(2).match(/../g).map((x) => parseInt(x, 16));
  return { number: parseInt(blk.number, 16), txs: txs.length, fullness, gwei, top, said, h, creates, sends };
}

function requestsFor(b) {
  const kind = (i) => SPOKEN[b.h[i] % SPOKEN.length];
  const out = ["close all windows"];
  if (b.txs === 0) return out;                         // an empty block leaves an empty desk
  if (b.fullness > 0.9) out.push(`make a 2 by 3 grid of six ${kind(0)} windows, none overlapping`);
  else if (b.fullness > 0.6) out.push(`open a ${kind(0)} window and a ${kind(1)} window`, "tile the windows");
  else if (b.fullness > 0.3) out.push(`open a ${kind(0)} window`);
  // one word, written large: a message from the block if anyone wrote one, HEAVY when gas is dear, else the busiest method
  const word = b.said.length ? b.said[b.h[2] % b.said.length] : b.gwei > 2 ? "heavy" : b.top.length ? b.top[0][0] : "";
  if (word) out.push(`open text editor, type ${word.toUpperCase()} big FIGlet`);
  return out;
}

// Words from the block that have a picture: method names split from camelCase (swapExactTokensForETH -> swap,
// tokens, eth), message words, and what the block did (a contract made, plain sends, dear gas). Busiest first;
// as many pictures as the block is busy, 3 to 8.
function artPlan(b) {
  if (!window.NanoArt || b.txs === 0) return "";
  const texts = b.top.map(([m]) => m).concat(b.said);
  if (b.creates) texts.push("factory");
  if (b.sends) texts.push("letter");
  if (b.gwei > 2) texts.push("fire");
  return window.NanoArt.plan(texts, Math.min(8, 4 + Math.round(b.txs / 60)), b.h);
}

let following = null, lastBlock = -1;
async function playBlock(tag) {
  const blk = await rpc("eth_getBlockByNumber", [tag, true]);
  const b = readBlock(blk);
  if (b.number === lastBlock) return;
  lastBlock = b.number;
  logLine("blk", `block ${b.number}: ${b.txs} txs, ${(b.fullness * 100).toFixed(0)}% full, base fee ${b.gwei.toFixed(2)} gwei` +
    (b.top.length ? `, most called ${b.top[0][0]} (${b.top[0][1]})` : "") +
    (b.said.length ? `, words: ${b.said.slice(0, 6).join(" ")}` : ""));
  for (const r of requestsFor(b)) await submit(r);
  const art = artPlan(b);
  if (art) {
    logLine("prog", art);
    const [ok, why] = await runProgram(art);
    if (!ok) logLine("err", "! " + why);
  }
}

function setupChain() {
  $("dblock").onclick = async () => {
    const n = $("dnum").value.trim();
    try { lastBlock = -1; await playBlock(n ? "0x" + (+n).toString(16) : "latest"); }
    catch (e) { logLine("err", "! " + e.message); }
  };
  $("dfollow").onchange = (e) => {
    clearInterval(following); following = null;
    if (e.target.checked) {
      const tick = () => !busy && playBlock("latest").catch((err) => logLine("err", "! " + err.message));
      tick(); following = setInterval(tick, 12000);
    }
  };
}
