// The contract, and the desk's reading of it, on a chain that lives for as long as this test (anvil). Nothing leaves this machine.
// usage: npm ci && npm test        about 10 s
import test, { after, before } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { createServer } from 'node:net';
import { Follow, chain } from '../embed/gap/sources.js';
import * as house from '../embed/gap/house.js';

const need = createRequire(import.meta.url), at = f => new URL(f, import.meta.url);
const out = JSON.parse(need('solc').compile(JSON.stringify({ language: 'Solidity', sources: { 'House.sol': { content: readFileSync(at('House.sol'), 'utf8') } },
  settings: { optimizer: { enabled: true, runs: 200 }, evmVersion: 'cancun', outputSelection: { '*': { '*': ['evm.bytecode.object', 'evm.deployedBytecode.object', 'evm.methodIdentifiers'] } } } })));
const wrong = (out.errors || []).filter(e => e.severity === 'error');
if (wrong.length) throw new Error(wrong.map(e => e.formattedMessage).join('\n'));
const { House } = out.contracts['House.sol'], ids = House.evm.methodIdentifiers;

const PRICE = 10n ** 15n, w = v => BigInt(v).toString(16).padStart(64, '0');
let node, url, me, you, they, where;
const rpc = async (method, ...params) => {
  const r = await (await fetch(url, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ jsonrpc: '2.0', id: 1, method, params }) })).json();
  if (r.error) throw new Error(r.error.message + ' ' + (r.error.data || ''));
  return r.result;
};
const data = (name, ...args) => '0x' + ids[name] + args.map(a => typeof a === 'string' && !a.startsWith('0x') ? a.padEnd(64, '0') : w(a)).join('');
const ask = (name, ...args) => rpc('eth_call', { to: where, data: data(name, ...args) }, 'latest');
const send = async (from, value, name, ...args) => { const h = await rpc('eth_sendTransaction', { from, to: where, value: '0x' + value.toString(16), data: data(name, ...args), gas: '0x7a120' }); const r = await done(h); if (r.status !== '0x1') throw new Error('reverted'); return r; };
const done = async h => { for (let i = 0; i < 50; i++) { const r = await rpc('eth_getTransactionReceipt', h); if (r) return r; await new Promise(f => setTimeout(f, 20)); } throw new Error('no receipt'); };
const no = (p, what) => assert.rejects(p, /revert/i, what);

before(async () => {
  const port = await new Promise(r => { const s = createServer().listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => r(p)); }); });
  const bin = need.resolve(`@foundry-rs/anvil-${process.platform}-${{ x64: 'amd64' }[process.arch] || process.arch}/bin/anvil`);
  node = spawn(bin, ['--port', String(port), '--hardfork', 'cancun', '--silent'], { stdio: 'ignore' });
  url = `http://127.0.0.1:${port}`;
  for (let i = 0; i < 100; i++) try { [me, you, they] = await rpc('eth_accounts'); break; } catch { await new Promise(r => setTimeout(r, 100)); }
  const uri = 'https://desk.example/room/', code = '0x' + House.evm.bytecode.object + w(PRICE) + w(64) + w(uri.length) + Buffer.from(uri).toString('hex').padEnd(64, '0');
  const r = await done(await rpc('eth_sendTransaction', { from: me, data: code, gas: '0x4c4b40' }));
  assert.equal(r.status, '0x1');
  where = r.contractAddress;
});
after(() => node && node.kill());

test('the table the desk was built with is the one the contract is read by', () => {
  execFileSync(process.execPath, [at('table.mjs').pathname, '--check']);
});

test('the topic of its one event', async () => { assert.equal(await rpc('web3_sha3', '0x' + Buffer.from('Room(uint256,bytes4)').toString('hex')), house.ROOM); });

test('rooms are lit in order, each for twice the one before, and there are twelve', async () => {
  await no(send(you, PRICE - 1n, 'light(uint256)', 1), 'too little');
  await no(send(you, PRICE + 1n, 'light(uint256)', 1), 'too much: nothing is kept that was not asked for');
  await no(send(you, PRICE, 'light(uint256)', 2), 'out of order');
  await no(ask('ownerOf(uint256)', 1), 'a dark room is nobody\'s');
  let paid = 0n;
  for (let n = 1; n <= 12; n++) {
    const price = BigInt(await ask('price()'));
    assert.equal(price, PRICE * 2n ** BigInt(n - 1));
    const r = await send(n % 2 ? you : they, price, 'light(uint256)', n);
    if (n === 2) { assert.ok(Number(r.gasUsed) < 90000, `lighting a room costs ${Number(r.gasUsed)} gas`); await no(send(they, price, 'light(uint256)', 2), 'sold a moment ago'); }
    paid += price;
  }
  assert.equal(paid, PRICE * 4095n);
  await no(ask('price()'), 'there is no thirteenth');
  await no(send(you, PRICE << 12n, 'light(uint256)', 13));
  assert.equal(BigInt(await rpc('eth_getBalance', where, 'latest')), paid);
});

test('only the holder says how a room is, and it goes with the room', async () => {
  const r = await send(you, 0n, 'set(uint256,bytes4)', 3, '02050300');
  assert.ok(Number(r.gasUsed) < 40000, `setting a room costs ${Number(r.gasUsed)} gas`);
  await no(send(they, 0n, 'set(uint256,bytes4)', 3, '00000000'));
  await no(send(they, 0n, 'transferFrom(address,address,uint256)', you, they, 3));
  await no(send(you, 0n, 'transferFrom(address,address,uint256)', you, '0x0', 3), 'not to nobody');
  await send(you, 0n, 'approve(address,uint256)', me, 3);
  await send(me, 0n, 'transferFrom(address,address,uint256)', you, they, 3);
  await no(send(me, 0n, 'set(uint256,bytes4)', 3, '00000000'), 'leave to use it ended with the sale');
  await no(send(you, 0n, 'set(uint256,bytes4)', 3, '00000000'));
  const h = await ask('house()');
  assert.equal(Number('0x' + h.slice(2, 66)), 12);
  assert.equal(h.slice(2 + 64 * 3, 2 + 64 * 3 + 8), '02050300');
  assert.equal(BigInt(await ask('balanceOf(address)', you)) + BigInt(await ask('balanceOf(address)', they)), 12n);
});

test('what was paid goes to the keeper and to nobody else', async () => {
  await no(send(you, 0n, 'take()'));
  await send(me, 0n, 'take()');
  assert.equal(BigInt(await rpc('eth_getBalance', where, 'latest')), 0n);
});

test('it is an ERC-721, with an address for each room', async () => {
  for (const id of ['01ffc9a7', '80ac58cd', '5b5e139f']) assert.equal(BigInt(await ask('supportsInterface(bytes4)', id)), 1n);
  assert.equal(BigInt(await ask('supportsInterface(bytes4)', 'ffffffff')), 0n);
  const text = async n => { const h = (await ask('tokenURI(uint256)', n)).slice(2); return Buffer.from(h.slice(128, 128 + 2 * parseInt(h.slice(64, 128), 16)), 'hex').toString(); };
  assert.equal(await text(3), 'https://desk.example/room/3');
  assert.equal(await text(12), 'https://desk.example/room/12');
  await no(send(they, 0n, 'safeTransferFrom(address,address,uint256)', they, where, 3), 'a contract that does not know what a room is');
});

test('a desk hears of it all from the log, in order and once', async () => {
  const heard = [], source = chain({ rpc: url, contract: where, from: 0, depth: 0, topics: house.topics, means: house.means });
  const follow = new Follow({ house: source }).add(async (name, a) => { heard.push(a); return 'ok'; });
  await follow.step();
  assert.deepEqual(heard.map(e => e.n), heard.map((_, i) => i + 1));
  assert.deepEqual(heard.filter(e => e.what === 'woke').map(e => +e.of), [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]);
  assert.deepEqual(heard.filter(e => e.what === 'room').map(e => [e.of, e.value]), [['3', '02050300']]);
  assert.ok(heard.every(e => e.at > 1.7e9 && !JSON.stringify(e).includes('0x')), 'with a time, and nobody\'s address');
  const n = heard.length;
  await follow.step();
  assert.equal(heard.length, n);
  await send(they, 0n, 'set(uint256,bytes4)', 3, '00050301');
  await follow.step();
  assert.deepEqual(heard.slice(n).map(e => [e.what, e.of, e.value, e.n]), [['room', '3', '00050301', n + 1]]);
});
