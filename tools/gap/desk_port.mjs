// A way to run a command on a desk in a terminal, through its socket: port(path)(name, {key: value}) answers with its text.
import { connect } from 'node:net';

export const port = path => (name, kv = {}) => new Promise((done, fail) => {
  const s = connect(path), got = [];
  s.setTimeout(3000, () => s.destroy(new Error('no answer')));
  s.on('connect', () => s.write([`cmd:${name}`, ...Object.entries(kv).map(([k, v]) => `${k}=${encodeURIComponent(v)}`)].join(' ') + '\n'));
  s.on('data', d => got.push(d)).on('end', () => done(Buffer.concat(got).toString().trim())).on('error', fail);
});
