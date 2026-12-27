// Share links: equations packed into the part of a link after "#", which browsers don't send to any server.
// #e=... is one equation, #s=... a set. No DOM here: web/test.mjs runs this too.
import { compile, checkSet, checkEquation } from './compiler.js';

const MAX = 200000;   // characters of JSON: more than any real set, and a stop for links made to fill the memory

const pipe = (bytes, stream) => new Blob([bytes]).stream().pipeThrough(stream).getReader();
async function collect(reader, max = Infinity) {
  const parts = [];
  let n = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    if ((n += value.length) > max) { reader.cancel().catch(() => {}); throw new Error('too big'); }
    parts.push(value);
  }
  return new Uint8Array(await new Blob(parts).arrayBuffer());
}

const row = (e) => [e.name, e.src, ...e.lo, ...e.hi];
const unrow = (r) => {
  if (!Array.isArray(r) || r.length !== 8) throw new Error('shape');
  return checkEquation({ name: r[0], src: r[1], lo: r.slice(2, 5), hi: r.slice(5, 8) });
};

/** One equation ({ name, src, lo, hi }) or a set ({ name, eqs }) -> the "#..." for a link. */
export async function toHash(x) {
  const json = JSON.stringify(x.eqs ? [x.name, x.eqs.map(row)] : row(x));
  const bytes = await collect(pipe(new TextEncoder().encode(json), new CompressionStream('deflate')));
  let s = '';
  for (const b of bytes) s += String.fromCharCode(b);
  return `#${x.eqs ? 's' : 'e'}=${btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')}`;
}

/** The reverse. null if the hash isn't a share link; throws if it is one but is damaged. */
export async function fromHash(hash) {
  const m = /^#([es])=(.*)$/.exec(hash);
  if (!m) return null;
  try {
    const bytes = Uint8Array.from(atob(m[2].replace(/-/g, '+').replace(/_/g, '/')), (c) => c.charCodeAt(0));
    const json = JSON.parse(new TextDecoder().decode(await collect(pipe(bytes, new DecompressionStream('deflate')), MAX)));
    const x = m[1] === 'e' ? unrow(json) : checkSet({ name: json[0], eqs: json[1].map(unrow) });
    for (const e of x.eqs ?? [x]) compile(e.src);
    return x;
  } catch {
    throw new Error('This link is damaged or incomplete. Ask for it again, or for the file.');
  }
}
