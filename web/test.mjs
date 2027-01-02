// `make web-test`: the page's compiler, interpreter and file against the C++ core (tools/run_set.cpp).
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { FUNCTIONS, compile, run, makeRegs, makeImage, makeUf2, readUf2, crc32, checkSet, LIMITS } from './compiler.js';
import { ORIGINALS, GLITCHSTORM, MIXED, CLOCKED, LISTENING, EXTRAS, WAVEFORMS } from './sets.js';
import { PATTERNS, parsePattern } from './patterns.js';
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
        for (let k = 0; k < 100; ++k) {
          const t = (k < 90 ? k * 7919 + n++ % 977 : 0xFFFFFFF0 + k) >>> 0;
          h = Math.imul(h ^ run(p, r, t, a, b, c, Math.imul(t, 37) >>> 0, (t >>> 5) & 255), 16777619);   // clock and other as in run_set
        }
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

// The sets that are only in the editor, on the module's side.
for (const s of [MIXED, EXTRAS, WAVEFORMS]) {
  check(checkSet(s).eqs.length === 16 && new Set(s.eqs.map((e) => e.name)).size === 16, `${s.name}: 16 different equations`);
  writeFileSync('build/web-test/editor.uf2', makeUf2(makeImage(s)));
  const prog = tool('build/web-test/editor.uf2');
  s.eqs.forEach((e, k) => check(jsSum(e) === prog[k], `${e.name}: the preview differs from the module`));
  console.log(s.name, 'load, % of the limit:', s.eqs.map((e) => Math.round(100 * compile(e.src).cycles / LIMITS.cycles)).join(' '));
}

{
  const eqs = [...LISTENING.eqs, ...ORIGINALS.eqs.slice(LISTENING.eqs.length)];
  writeFileSync('build/web-test/listening.bin', makeImage({ name: 'listening', eqs }));
  const prog = tool('build/web-test/listening.bin');
  eqs.forEach((e, k) => check(jsSum(e) === prog[k], `${e.name}: the preview differs from the module`));
  writeFileSync('build/web-test/clocked.uf2', makeUf2(makeImage(checkSet(CLOCKED))));
  const clocked = tool('build/web-test/clocked.uf2');
  CLOCKED.eqs.forEach((e, k) => check(jsSum(e) === clocked[k], `${e.name}: the preview differs from the module`));
  console.log(CLOCKED.name, 'load, % of the limit:', CLOCKED.eqs.map((e) => Math.round(100 * compile(e.src).cycles / LIMITS.cycles)).join(' '));
  check(CLOCKED.eqs.length === 16 && CLOCKED.eqs.every((e) => compile(e.src).clk && !compile(e.src).other), 'every clocked equation follows CLOCK');
  check(LISTENING.eqs.every((e) => { const p = compile(e.src); return p.clk || p.other; }), 'listening equations say what they need');
  check([...ORIGINALS.eqs, ...GLITCHSTORM.eqs, ...MIXED.eqs, ...EXTRAS.eqs, ...WAVEFORMS.eqs].every((e) => { const p = compile(e.src); return !p.clk && !p.other; }), 'the other sets play on older firmware');
}

// The waveforms: every setting sounds, every knob does something, and at their plainest all play the same note.
for (const e of WAVEFORMS.eqs) {
  const p = compile(e.src), r = makeRegs(p), at = (t, k) => run(p, r, t, ...k);
  const wave = (k) => Array.from({ length: 4096 }, (_, i) => at(i * 5, k));
  const spread = (w) => { const m = w.reduce((x, y) => x + y) / w.length; return Math.sqrt(w.reduce((x, y) => x + (y - m) ** 2, 0) / w.length); };
  const mid = e.lo.map((lo, k) => Math.round((lo + e.hi[k]) / 2));
  for (let a = 0; a <= 5; ++a) for (let b = e.lo[1]; b <= e.hi[1]; ++b) for (let c = e.lo[2]; c <= e.hi[2]; c += 2)
    if (spread(wave([a, b, c])) < 20) check(false, `${e.name}: too quiet at ${a} ${b} ${c}`);
  for (let k = 0; k < 3; ++k) {
    const next = mid.slice(); next[k] = e.hi[k];
    const u = wave(mid), v = wave(next);
    check(u.filter((x, i) => Math.abs(x - v[i]) > 1).length > 100, `${e.name}: knob ${'ABC'[k]} does nothing`);
  }
  const plain = [0, { Pulse: 8, Steps: 16, Noise: 5, 'Random wave': 1, AM: 8 }[e.name] ?? e.lo[1], e.name === 'Interval' || e.name === 'Chord' ? 0 : e.lo[2]];
  const note = (k, size) => { for (let t = 0; t < 2048; ++t) if (at(t, k) !== at(t + size, k)) return false; return true; };
  if (!['Supersaw', 'Chord'].includes(e.name)) check(note(plain, 256) && !note(plain, 128), `${e.name}: one cycle isn't 256 of t`);
  if (!['Supersaw', 'Chord'].includes(e.name)) check(note([3, ...plain.slice(1)], 32), `${e.name}: a isn't octaves`);
}

// Patterns against what they mean, worked out here another way: [start, length (steps), note or level] for each event.
const val = (src, t, a = 0, b = 0, c = 0) => { const p = compile(src); return run(p, makeRegs(p), t, a, b, c); };
const events = [
  ['c3 e3 g3 c4', 4, [[0, 1, 36], [1, 1, 40], [2, 1, 43], [3, 1, 48]]],
  ['c3 [e3 g3] ~ bb2', 4, [[0, 1, 36], [1, .5, 40], [1.5, .5, 43], [3, 1, 34]]],
  ['c [d e f] | g a#5', 4, [[0, 1, 36], [1, 1 / 3, 38], [4 / 3, 1 / 3, 40], [5 / 3, 1 / 3, 41], [2, 1, 43], [3, 1, 70]]],
  ['g*2 c0 b8 ~', 4, [[0, .5, 43], [.5, .5, 43], [1, 1, 0], [2, 1, 107]]],
  ['[c3 [d3 e3]] [~ f#4]', 2, [[0, .5, 36], [.5, .25, 38], [.75, .25, 40], [1.5, .5, 54]]],
];
for (const [text, steps, list] of events)
  for (const [clock, a] of [['t >> 11', 0], ['t >> a', 9]]) {
    const bits = a || 11, pt = compile(`tune("${text}", ${clock})`), pb = compile(`beat("${text}", ${clock})`), pp = compile(`play("${text}", ${clock})`);
    const rt = makeRegs(pt), rb = makeRegs(pb), rp = makeRegs(pp);
    for (let t = 0; t < 3 * steps << bits; t += 5) {
      const pos = (t / 2 ** bits) % steps, e = list.find(([at, len]) => pos >= at - 1e-9 && pos < at + len - 1e-9);
      const ramp = run(pt, rt, t, a, 0, 0), level = run(pb, rb, t, a, 0, 0);
      const wantLevel = e ? 255 * (1 - (pos - e[0]) / e[1]) : 0;
      let bad = Math.abs(level - wantLevel) > 2.5;
      if (e) {   // the ramp: t * 4 at c3, 12 equal semitones, within 6 cents
        const m = 4 * 2 ** ((e[2] - 36) / 12), near = [-1, 1].map((x) => t * m * 2 ** (x * 6 / 1200));
        bad ||= Math.floor(near[1]) - Math.floor(near[0]) < 200 && ![0, 1, 2].some((x) => ((ramp - Math.floor(near[0]) + x) & 255) <= Math.floor(near[1]) - Math.floor(near[0]) + 2 * x);
      }
      bad ||= run(pp, rp, t, a, 0, 0) !== 128 + (((ramp - 128) * level) >> 8);
      if (bad) { check(false, `pattern "${text}" with ${clock} at step ${pos}: ${ramp} ${level}, wanted ${e} ${wantLevel}`); break; }
    }
  }
for (let h = 0; h <= 9; ++h) for (let n = 1; n <= 9; ++n) for (let s = 0; s < 20; ++s) {
  const want = ((s % n) * h) % n < h ? 255 : 0;
  if (val(`euclid(${h}, ${n}, t >> 11)`, s << 11) !== want || val('euclid(b, c, t >> a)', s << 11, 11, h, n) !== want) check(false, `euclid(${h}, ${n}) at ${s}`);
}
// clk counts steps, and patterns can split and fade them; a clock slowed twice still fades.
const at = (src, fine, other = 0) => { const p = compile(src); return run(p, makeRegs(p), 1000, 1, 0, 0, fine, other); };
check(at('clk', 5 * 256 + 99) === 5 && at('other', 0, 77) === 77 && at('clk = 3; other = clk; other', 9999, 1) === 3, 'clk and other');
check(at('beat("x", clk)', 3 * 256 + 64) === 191 && at('beat("x [x x]", clk)', 256 + 192) === 127, 'patterns on clk');
check(at('beat("x", clk >> 1)', 256) === 127 && at('beat("x", clk >> a)', 256) === 127, 'patterns on a slower clk');
check(val('s = t >> a; beat("x", s >> 1)', 2048, 11) === 127, 'patterns on a clock slowed twice');
check([0, 1, 2, 3, 4, 5, 6, 7].every((n) => val(`scale("c3 major", ${n})`, 1 << 6) === val(`tune("${'c3 d3 e3 f3 g3 a3 b3 c4'.split(' ')[n]}", t >> 9)`, 1 << 6)), 'scale');
check(val('beat("x o", t >> 11)', 0) === 255 && Math.abs(val('beat("x o", t >> 11)', 2048) - 110) < 2, 'soft hits');
check(val('tune = t * 3; tune + 1', 5) === 16 && Object.keys(PATTERNS).every((n) => val(`${n} = t; ${n}`, 7) === 7), 'old names still work as names');
check(parsePattern('x..x').cells.length === 4, 'hits without spaces');

// Random equations, C++ against JavaScript: every operator and function.
let seed = 7;
const rnd = (n) => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return (seed >>> 8) % n; };
const pick = (list) => list[rnd(list.length)];
const gen = (d) => {
  if (d === 0) return pick(['t', 't', 't', 'a', 'b', 'c', 'clk', 'other', String(rnd(300)), '0x' + (rnd(1 << 24) * 200).toString(16), 'u']);
  const x = () => gen(d - 1);
  return pick([
    () => `(${x()} ${pick(['+', '-', '*', '/', '%', '<<', '>>', '&', '|', '^', '<', '>', '<=', '>=', '==', '!=', '&&', '||'])} ${x()})`,
    () => `(${x()} ${pick(['>>', '&', '*', '^'])} ${x()})`,
    () => `(${x()} ? ${x()} : ${x()})`,
    () => `${pick(['-', '~', '!'])}(${x()})`,
    () => `${pick(['pent', 'tri', 'hash', 'ones', 'out'])}(${x()})`,
    () => `${pick(['vca', 'decay', 'gain', 'min', 'max'])}(${x()}, ${x()})`,
    () => `[1, 200, ${rnd(256)}][${x()}]`,
    () => `tune("c3 [e3 g#4] ~ bb2", ${x()} >> ${rnd(14)})`,
    () => `beat("${pick(['x..x', 'x [x o x] .', 'x...x..x.x..x...'])}", ${x()} >> ${pick(['a', '11'])})`,
    () => `euclid(${x()}, ${x()}, ${x()} >> b)`,
    () => `scale("minor", ${x()})`,
  ])();
};
for (let round = 0; round < 25; ++round) {
  const eqs = [];
  while (eqs.length < 16) {
    const src = `u = t * 3; u = ${gen(2)}; ${gen(4)}`;
    try { compile(src); } catch (e) { if (!/Too m|too m|too long|plain clock/.test(e.message)) check(false, `${e.message}: ${src}`); continue; }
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
  ['t ? 1', 5, /":"/], ['[1, 300][t]', 4, /0 to 255/], ['t @ 2', 2, /isn't used/], ['t += 1', 3, /in full/], ['constructor(t)', 0, /no constructor/], ['tri = 4; t', 0, /built-in/], ['tune("c3 h", t >> 11)', 9, /isn't used in patterns/], ['tune("c3 [e3", t >> 11)', 9, /Missing "\]"/],
  ['p = "c3 q"; tune(p, t >> 9)', 8, /isn't used in patterns/], ['beat("x x", t / 3000)', 0, /plain clock/], ['tune("x x", t >> 11)', 0, /needs notes/], ['scale("c3 odd", t)', 0, /scales are/],
  ['tune(t)', 5, /text in quotes/], ['p = "c3"; p', 10, /is a pattern/]]) {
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
refused((d) => { d.set([29, 40, 0, 2], 32 + 156); }, 'an input that is not there');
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
const guide = readFileSync('docs/Writing Equations.md', 'utf8'), reference = readFileSync('docs/Functions.md', 'utf8');
for (const [page, text] of [['guide', guide], ['function reference', reference]]) {
const examples = [...text.matchAll(/```c\n([\s\S]*?)\n```\n\n\[Hear it: (.+)\]\([^#]*(#.+)\)/g)];
check(examples.length > 0 && examples.length === text.split('```c').length - 1, `${page}: an example has no link`);
for (const [, src, name, hash] of examples) {
  const e = await fromHash(hash);
  check(e.src === src && e.name === name, `${page}: the link of "${name}" is another equation`);
  const p = compile(src), r = makeRegs(p), mid = e.lo.map((lo, k) => lo + Math.round((e.hi[k] - lo) / 2));   // as the page starts
  const heard = new Set(Array.from({ length: 4096 }, (_, i) => run(p, r, i * 7, ...mid, i * 7 >> 3, i * 42 & 255)));
  check(heard.size > 1, `${page}: "${name}" is silent`);
}
console.log(`${page}: ${examples.length} examples`);
}
for (const f of [...FUNCTIONS, 'clk', 'other']) check(new RegExp(`^## .*\`${f}\\b`, 'm').test(reference), `function reference: ${f} is missing`);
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
console.log(`guide: ${Object.keys(plain).length} plain versions`);

if (bad) { console.log(`${bad} failure(s)`); process.exit(1); }
console.log('web tests passed');
