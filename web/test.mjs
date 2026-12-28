// `make web-test`: the page's compiler, interpreter and file against the C++ core (tools/run_set.cpp).
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { compile, run, makeRegs, makeImage, makeUf2, readUf2, crc32, checkSet, LIMITS } from './compiler.js';
import { ORIGINALS, GLITCHSTORM } from './sets.js';
import { toHash, fromHash } from './share.js';
import { deflateSync } from 'node:zlib';

let bad = 0;
const check = (ok, what) => { if (!ok) { ++bad; console.log('FAIL', what); } };
const tool = (arg) => { try { return execFileSync('build/desktop/run_set', [arg]).toString().trim().split('\n'); } catch (e) { return [String(e.stdout).trim()]; } };
mkdirSync('build/web-test', { recursive: true });

// Both built-in sets: C++ function = compiled program in C++ = compiled program in JavaScript.
const builtin = tool('builtin');
const jsSum = (e) => {
  const p = compile(e.src), r = makeRegs(p);
  let h = 2166136261, n = 0;
  for (let a = e.lo[0]; a <= e.hi[0]; ++a)
    for (let b = e.lo[1]; b <= e.hi[1]; b += 1 + Math.floor((e.hi[1] - e.lo[1]) / 12))
      for (let c = e.lo[2]; c <= e.hi[2]; ++c)
        for (let k = 0; k < 100; ++k) h = Math.imul(h ^ run(p, r, (k < 90 ? k * 7919 + n++ % 977 : 0xFFFFFFF0 + k) >>> 0, a, b, c), 16777619);
  return (h >>> 0).toString(16).padStart(8, '0');
};
for (const [s, first] of [[ORIGINALS, 0], [GLITCHSTORM, 16]]) {
  const path = `build/web-test/${s.name}.uf2`;
  writeFileSync(path, makeUf2(makeImage(s)));
  const prog = tool(path);
  s.eqs.forEach((e, k) => {
    check(prog[k] === builtin[first + k], `${e.name}: program differs from the built-in equation`);
    check(jsSum(e) === prog[k], `${e.name}: the preview differs from the module`);
  });
  console.log(s.name, 'load, % of the limit:', s.eqs.map((e) => Math.round(100 * compile(e.src).cycles / LIMITS.cycles)).join(' '));
}

// Random equations, C++ against JavaScript: every operator and function.
let seed = 7;
const rnd = (n) => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return (seed >>> 8) % n; };
const pick = (list) => list[rnd(list.length)];
const gen = (d) => {
  if (d === 0) return pick(['t', 't', 't', 'a', 'b', 'c', String(rnd(300)), '0x' + (rnd(1 << 24) * 200).toString(16), 'u']);
  const x = () => gen(d - 1);
  return pick([
    () => `(${x()} ${pick(['+', '-', '*', '/', '%', '<<', '>>', '&', '|', '^', '<', '>', '<=', '>=', '==', '!=', '&&', '||'])} ${x()})`,
    () => `(${x()} ${pick(['>>', '&', '*', '^'])} ${x()})`,
    () => `(${x()} ? ${x()} : ${x()})`,
    () => `${pick(['-', '~', '!'])}(${x()})`,
    () => `${pick(['pent', 'tri', 'hash', 'ones', 'out'])}(${x()})`,
    () => `${pick(['vca', 'decay', 'gain', 'min', 'max'])}(${x()}, ${x()})`,
    () => `[1, 200, ${rnd(256)}][${x()}]`,
  ])();
};
for (let round = 0; round < 25; ++round) {
  const eqs = [];
  while (eqs.length < 16) {
    const src = `u = t * 3; u = ${gen(2)}; ${gen(4)}`;
    try { compile(src); } catch (e) { if (!/Too m|too m/.test(e.message)) check(false, `${e.message}: ${src}`); continue; }
    eqs.push({ name: `R${eqs.length}`, src, lo: [0, 0, 0], hi: [9, 30, 9] });
  }
  writeFileSync('build/web-test/random.bin', makeImage({ name: 'random', eqs }));
  const prog = tool('build/web-test/random.bin');
  eqs.forEach((e, k) => check(jsSum(e) === prog[k], `random: ${e.src}`));
}

// JavaScript's own arithmetic agrees where the languages do (precedence).
for (const src of ['t & t >> 8', 't * 5 & t >> 7 | t * 3 & t >> 10', 't * ((t >> 12 | t >> 8) & 63 & t >> 4)', 't >> 6 & 1 ? t >> 5 : t >> 4', '(t % 42) * (t >> 4) | 0x15 - (t >> 14 & 3) == 2', 't < 5000 || t > 9000 && t % 3 == 1']) {
  const p = compile(src), r = makeRegs(p), f = new Function('t', `return (${src}) & 255`);
  for (let t = 0; t < 40000; t += 13) if (run(p, r, t, 0, 0, 0) !== f(t)) { check(false, `not as JavaScript: ${src} at ${t}`); break; }
}
check(run(compile('"3636"[t] & 15'), makeRegs(compile('"3636"[t] & 15')), 5, 0, 0, 0) === 6, 'text as a list');

// Mistakes are explained, and point at the place.
for (const [src, at, why] of [['', 0, /Write an equation/], ['t +', 3, /too soon/], ['t * 1.5', 4, /whole numbers/], ['(t', 2, /Missing "\)"/], ['t)', 1, /too many/],
  ['foo & t', 0, /isn't defined/], ['sin(t)', 0, /no sin/], ['t t', 2, /missing here/], ['vca(t)', 0, /two values/], ['s = t', 5, /equation itself/],
  ['t ? 1', 5, /":"/], ['[1, 300][t]', 4, /0 to 255/], ['t @ 2', 2, /isn't used/], ['t += 1', 3, /in full/], ['constructor(t)', 0, /no constructor/], ['tri = 4; t', 0, /built-in/]]) {
  let e;
  try { compile(src); } catch (x) { e = x; }
  check(e && e.at === at && why.test(e.message), `error for "${src}": ${e && `${e.message} (at ${e.at})`}`);
}
for (const src of [Array(60).fill('t % 7').map((x, i) => `${x} * ${i + 3}`).join(' + '), '('.repeat(500) + 't', '-'.repeat(1500) + 't', '['.repeat(900)]) {
  let e;
  try { compile(src); } catch (x) { e = x; }
  check(e && e.name === 'Error' && Number.isFinite(e.at), `limits: ${src.slice(0, 20)}`);
}

// The file: round trip, damage refused everywhere, programs that break the rules refused by the module.
const img = makeImage(ORIGINALS), uf2 = makeUf2(img);
check(JSON.stringify(readUf2(uf2)) === JSON.stringify(checkSet(ORIGINALS)), 'round trip');
const broken = uf2.slice(); broken[700] ^= 1;
try { readUf2(broken); check(false, 'damage accepted'); } catch { /* good */ }
writeFileSync('build/web-test/bad.uf2', broken);
check(tool('build/web-test/bad.uf2')[0] === 'refused', 'VCV accepted a damaged .uf2');
const refused = (change, what, fixCrc = true) => {
  const d = img.slice(), v = new DataView(d.buffer);
  change(d, v);
  if (fixCrc) v.setUint32(16, crc32(d.subarray(32)), true);
  writeFileSync('build/web-test/bad.bin', d);
  check(tool('build/web-test/bad.bin')[0] === 'refused', `module accepted: ${what}`);
};
refused((d) => { d[100] ^= 4; }, 'bad checksum', false);
refused((d) => { d[32 + 156] = 99; }, 'unknown operation');
refused((d) => { d[32 + 157] = 200; }, 'register out of range');
refused((d) => { d[32 + 157] = 2; }, 'writing to b');
refused((d) => { d[32 + 158] = 63; }, 'reading an empty register');
refused((d) => { d[32 + 23] = 113; }, 'too many operations');
refused((d) => { d[32 + 25] = 63; }, 'empty result');
refused((d) => { d[32 + 16] = 200; }, 'range upside down');
refused((d) => { d[32 + 4 * 668 + 604] = 60; }, 'list longer than its bytes');
refused((d, v) => v.setUint32(12, 1 << 30, true), 'huge source', false);

// Share links.
const one = { ...ORIGINALS.eqs[3], name: 'Bäss 🎵' }, h1 = await toHash(one), h2 = await toHash(checkSet(ORIGINALS));
check(JSON.stringify(await fromHash(h1)) === JSON.stringify(checkSet({ eqs: Array(16).fill(one) }).eqs[0]), 'equation link round trip');
check(JSON.stringify(await fromHash(h2)) === JSON.stringify(checkSet(ORIGINALS)), 'set link round trip');
check(await fromHash('#help') === null && await fromHash('') === null, 'other hashes are ignored');
const packed = (x) => deflateSync(typeof x === 'string' ? x : JSON.stringify(x)).toString('base64url');
for (const [what, h] of [['cut short', h2.slice(0, -40)], ['empty', '#e='], ['not base64', '#e=%%%'], ['wrong shape', `#e=${packed([1, 2])}`], ['not a set', `#s=${packed(['x', [1]])}`],
  ['does not compile', `#e=${packed(['x', 't +', 0, 0, 0, 9, 9, 9])}`], ['huge', `#e=${packed('[' + ' '.repeat(5e7) + ']')}`]]) {
  let ok = false;
  try { await fromHash(h); } catch (e) { ok = /damaged/.test(e.message); }
  check(ok, `link accepted: ${what}`);
}
console.log(`share links: ${h1.length} characters for one equation, ${h2.length} for a set`);

// The guide: every example compiles, and its link opens the equation that is printed there.
const guide = readFileSync('docs/Writing Equations.md', 'utf8');
const examples = [...guide.matchAll(/```c\n([\s\S]*?)\n```\n\n\[Hear it: (.+)\]\([^#]*(#.+)\)/g)];
check(examples.length > 0 && examples.length === guide.split('```c').length - 1, 'a guide example has no link');
for (const [, src, name, hash] of examples) {
  const e = await fromHash(hash);
  check(e.src === src && e.name === name, `guide: the link of "${name}" is another equation`);
}
// Its plain versions of the helpers, as another (JavaScript) player would run them.
const plain = Object.fromEntries([...guide.matchAll(/^\| `(\w+)\(([^)]*)\)` \| `([^`]+)` \|$/gm)].map(([, f, args, js]) => [f, new Function(...args.split(', '), 'min', 'max', `return (${js})`)]));
for (const [f, args] of [['tri', ['t']], ['pent', ['t']], ['decay', ['t', '11']], ['vca', ['t', 't >> 5 & 255']]]) {
  const p = compile(`${f}(${args})`), r = makeRegs(p);
  for (let t = 0; t < 30000; t += 7) {
    const js = plain[f](...args.map((x) => new Function('t', `return ${x}`)(t)), Math.min, Math.max);
    if ((Math.floor(js) & 255) !== run(p, r, t, 0, 0, 0)) { check(false, `guide: the plain ${f}() differs at t = ${t}`); break; }
  }
}
{
  const p = compile('out(gain(t, 6) + gain(t * 3, 5))'), r = makeRegs(p);
  for (let t = 0; t < 2000; ++t) {
    const js = plain.out(plain.gain(t, 6) + plain.gain(t * 3, 5), Math.min, Math.max);
    if (Math.abs(js - run(p, r, t, 0, 0, 0)) >= 1) { check(false, `guide: the plain mixer differs at t = ${t}`); break; }
  }
}
console.log(`guide: ${examples.length} examples, ${Object.keys(plain).length} plain versions`);

if (bad) { console.log(`${bad} failure(s)`); process.exit(1); }
console.log('web tests passed');
