// The equation language: text -> the small programs that dsp/include/bytebeat/program.h describes, the same
// interpreter in JavaScript (for the preview), and the .uf2 file. No DOM here: node runs this too (web/test.mjs).

import { PATTERNS, buildPattern, parsePattern, PatternError } from './patterns.js';

export const LIMITS = { regs: 64, consts: 32, ops: 112, table: 64, vars: 4, cycles: 1150, name: 15, source: 2000 };
const FLASH = 0x10100000, HEADER = 32, PROGRAM = 668, MAX_BYTES = 128 * 1024;

const OPS = ['move', '+', '-', '*', '/', '%', '<<', '>>', '&', '|', '^', '<', '>', '<=', '>=', '==', '!=', 'select', 'table',
  'pent', 'tri', 'vca', 'decay', 'hash', 'ones', 'gain', 'out', 'min', 'max', 'in'];
const CODE = Object.fromEntries(OPS.map((n, i) => [n, i]));
const FUNCS = { pent: 1, tri: 1, vca: 2, decay: 2, hash: 1, ones: 1, gain: 2, out: 1, min: 2, max: 2 };

/** Every name that can be called, for the test that the reference has them all. */
export const FUNCTIONS = [...Object.keys(FUNCS), ...Object.keys(PATTERNS)];

// Processor cycles on the module per operation, counted from the compiled firmware (Runner::run), not measured.
const CYCLES = {
  '/': 28, '%': 31, '<<': 22, '>>': 22, '<': 21, '>': 21, '<=': 21, '>=': 21, '==': 21, '!=': 21, select: 23, table: 33,
  pent: 27, tri: 24, vca: 24, decay: 24, hash: 25, ones: 30, gain: 21, out: 23, min: 21, max: 21,
};
const cyclesOf = (op) => CYCLES[op] ?? 19;

const PENT = [24, 27, 30, 36, 40, 48, 54, 60, 72, 80, 96, 108, 120, 144, 160];
const shr = (x, n) => (n < 32 ? x >>> n : 0);

/** One operation on unsigned 32-bit numbers, exactly as Runner::run does it. */
export function apply(op, x, y, table) {
  switch (op) {
    case 0: return x;
    case 1: return (x + y) >>> 0;
    case 2: return (x - y) >>> 0;
    case 3: return Math.imul(x, y) >>> 0;
    case 4: return y ? Math.floor(x / y) : 0xFFFFFFFF;
    case 5: return y ? x % y : x;
    case 6: return y < 32 ? (x << y) >>> 0 : 0;
    case 7: return shr(x, y);
    case 8: return (x & y) >>> 0;
    case 9: return (x | y) >>> 0;
    case 10: return (x ^ y) >>> 0;
    case 11: return +(x < y);
    case 12: return +(x > y);
    case 13: return +(x <= y);
    case 14: return +(x >= y);
    case 15: return +(x === y);
    case 16: return +(x !== y);
    case 18: return table[x % table.length];
    case 19: return PENT[x % 15];
    case 20: x &= 255; return x < 128 ? 2 * x : 511 - 2 * x;
    case 21: return 128 + ((((x & 255) - 128) * (y & 255)) >> 8);
    case 22: return 255 - (shr(x, (y - 8) >>> 0) & 255);
    case 23: x = Math.imul(x, 0x9E3779B1) >>> 0; x = (x ^ (x >>> 15)) >>> 0; x = Math.imul(x, 0x85EBCA77) >>> 0; return (x ^ (x >>> 13)) >>> 0;
    case 24: { let n = 0; for (; x; x = (x & (x - 1)) >>> 0) ++n; return n; }
    case 25: return Math.imul((x & 255) - 128, y) >>> 0;
    case 26: { const s = 128 + Math.trunc((x | 0) / 8); return s < 0 ? 0 : s > 255 ? 255 : s; }
    case 27: return x < y ? x : y;
    case 28: return x > y ? x : y;
  }
  throw new Error(`operation ${op}`);
}

/** Runs a compiled program; `regs` is its Uint32Array(64) from makeRegs. clock: the count * 256 + how far through the
 *  step; other: the other channel's last sample. */
export function run(prog, regs, t, a, b, c, clock = 0, other = 0) {
  regs[0] = t; regs[1] = a; regs[2] = b; regs[3] = c;
  for (const w of prog.ops) {
    const op = w & 255, d = (w >>> 8) & 255, x = regs[(w >>> 16) & 255], y = w >>> 24;
    regs[d] = op === 17 ? (regs[d] ? x : regs[y])
      : op === 29 ? (y ? other : clock) >>> 0
      : op === 18 ? apply(18, x, 0, prog.tableAt[y]) : apply(op, x, regs[y]);
  }
  return regs[prog.result] & 255;
}
export function makeRegs(prog) {
  const r = new Uint32Array(LIMITS.regs);
  r.set(prog.consts, LIMITS.vars);
  return r;
}

export class EquationError extends Error {
  constructor(message, at, length = 1) { super(message); this.at = at; this.length = length; }
}
const fail = (message, tok) => { throw new EquationError(message, tok.at, Math.max(1, tok.text.length)); };

function tokens(src) {
  const out = [];
  const re = /(\s+|\/\/[^\n]*|\/\*[\s\S]*?\*\/)|(0[xX][0-9a-fA-F]+|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?|\.\d+)|([A-Za-z_]\w*)|("[^"\n]*"|'[^'\n]*')|(<<|>>>|>>|<=|>=|===|!==|==|!=|&&|\|\||[-+*/%&|^~!<>=?:;,()[\]{}.])/y;
  let at = 0;
  while (at < src.length) {
    re.lastIndex = at;
    const m = re.exec(src);
    if (!m) throw new EquationError(src[at] === '"' || src[at] === "'" ? 'This text has no closing quote.' : `"${src[at]}" isn't used in equations.`, at);
    const kind = m[2] ? 'num' : m[3] ? 'name' : m[4] ? 'str' : 'op';
    if (!m[1]) out.push({ kind, text: m[0], at });
    at = re.lastIndex;
  }
  out.push({ kind: 'end', text: '', at: src.length });
  return out;
}

const LEVELS = [['||'], ['&&'], ['|'], ['^'], ['&'], ['==', '!=', '===', '!=='], ['<', '>', '<=', '>='], ['<<', '>>', '>>>'], ['+', '-'], ['*', '/', '%']];

/**
 * Compiles an equation. Returns { ops, consts, table, tableAt, result, cycles }, or throws EquationError with the
 * position of the problem. Repeated parts are worked out once, and constant parts not at all.
 */
export function compile(src) {
  try { return build(src, false); } catch (e) {
    if (!e.listsFull) throw e;
    try { return build(src, true); } catch { throw e; }   // on/off patterns as numbers: slower, but they leave the lists alone
  }
}
function build(src, pack) {
  if (src.length > LIMITS.source) throw new EquationError(`An equation can be up to ${LIMITS.source} characters long.`, LIMITS.source);
  const toks = tokens(src);
  let i = 0;
  const peek = () => toks[i], is = (s) => peek().kind === 'op' && peek().text === s;
  const take = (s) => (is(s) ? toks[i++] : null);
  const need = (s, why) => take(s) || fail(peek().kind === 'end' ? `${why} The equation ends too soon.` : why, peek());

  // Nodes: a graph in which equal parts are the same node.
  const nodes = [], seen = new Map();
  const node = (op, args = [], extra) => {
    const key = `${op}|${args.join()}|${extra ?? ''}`;
    if (!seen.has(key)) { seen.set(key, nodes.length); nodes.push({ op, args, extra }); }
    return seen.get(key);
  };
  const num = (v) => node('const', [], v >>> 0);
  const constOf = (n) => (nodes[n].op === 'const' ? nodes[n].extra : undefined);
  const make = (op, ...args) => {
    const [x, y] = args.map(constOf);
    if (op === 'select') return x !== undefined ? (x ? args[1] : args[2]) : args[1] === args[2] ? args[1] : node(op, args);
    if (x !== undefined && (args.length < 2 || y !== undefined)) return num(apply(CODE[op], x, y));
    if (y === 0 && ['+', '-', '|', '^', '<<', '>>'].includes(op)) return args[0];
    if (x === 0 && ['+', '|', '^'].includes(op)) return args[1];
    if (y === 1 && ['*', '/'].includes(op)) return args[0];
    if (x === 1 && op === '*') return args[1];
    if (['+', '*', '&', '|', '^', '==', '!=', 'min', 'max'].includes(op) && args[0] > args[1]) args.reverse();
    return node(op, args);
  };
  const truth = (n) => (['<', '>', '<=', '>=', '==', '!='].includes(nodes[n].op) ? n : make('!=', n, num(0)));

  const env = new Map(['t', 'a', 'b', 'c'].map((n, k) => [n, node('var', [], k)]));
  const pulse = node('in', [], 0);
  env.set('clk', make('>>', pulse, num(8)));   // so clk is a clock like t >> 11: patterns can split and fade its steps
  env.set('other', node('in', [], 1));

  const env0 = Object.fromEntries(env);
  // tune("c3 e3", t >> 11) and friends: patterns.js turns them into ordinary nodes.
  const texts = new Map();   // name = "c3 e3";
  function pattern(tok) {
    const kind = PATTERNS[tok.text], fine = `${tok.text}(${kind.text ? (tok.text === 'scale' ? '"c3 minor", t >> 11' : tok.text === 'beat' ? '"x..x", t >> 11' : '"c3 e3 g3", t >> 11') : '3, 8, t >> 11'})`;
    let text, textTok = tok;
    if (kind.text) {
      const p = toks[i++];
      if (p.kind === 'str') { text = p.text.slice(1, -1); textTok = p; }
      else if (p.kind === 'name' && texts.has(p.text)) text = texts.get(p.text);
      else fail(`${tok.text}() starts with text in quotes: ${fine}.`, p);
      need(',', `Write it as ${fine}.`);
    }
    const args = [];
    if (!is(')')) do args.push(expr()); while (take(','));
    need(')', `Missing ")" after ${tok.text}(...`);
    if (args.length !== kind.args) fail(`Write it as ${fine}.`, tok);
    // x >> n as [x, n], and (x >> m) >> n as [x, m + n].
    const clockOf = (n) => {
      if (nodes[n].op !== '>>') return undefined;
      const [x, by] = nodes[n].args, inner = clockOf(x);
      return inner ? [inner[0], make('+', inner[1], by)] : [x, by];
    };
    const table = (items, index) => { const c = constOf(index); return c !== undefined ? num(items[c % items.length]) : node('table', [index], items.join()); };
    try {
      return buildPattern(tok.text, text, args, { make, num, table, pack, constOf, t: env.get('t'), clockOf, fail: (m) => fail(m, tok) });
    } catch (e) {
      if (!(e instanceof PatternError)) throw e;
      throw textTok === tok ? new EquationError(e.message, tok.at, tok.text.length) : new EquationError(e.message, textTok.at + 1 + e.at, e.length);
    }
  }

  let depth = 0;
  function expr() {
    if (++depth > 60) fail('Too many brackets inside each other.', peek());
    const cond = binary(0);
    let r = cond;
    if (take('?')) {
      const yes = expr();
      need(':', 'A "?" needs a ":" with the other choice.');
      r = make('select', cond, yes, expr());
    }
    --depth;
    return r;
  }
  function binary(level) {
    if (level === LEVELS.length) return unary();
    let x = binary(level + 1);
    while (peek().kind === 'op' && LEVELS[level].includes(peek().text)) {
      const op = { '===': '==', '!==': '!=', '>>>': '>>' }[peek().text] ?? peek().text;
      ++i;
      if (is('=')) fail('Write it out in full, for example u = u + 1.', peek());
      const y = binary(level + 1);
      x = op === '&&' ? make('&', truth(x), truth(y)) : op === '||' ? truth(make('|', x, y)) : make(op, x, y);
    }
    return x;
  }
  function unary() {
    if (++depth > 60) fail('Too many signs or brackets in a row.', peek());
    const r = take('-') ? make('-', num(0), unary()) : take('+') ? unary() : take('~') ? make('^', unary(), num(0xFFFFFFFF))
      : take('!') ? make('==', unary(), num(0)) : postfix();
    --depth;
    return r;
  }
  function table(bytes, tok) {
    need('[', 'A list needs [ ] after it to pick one item, for example [4, 5, 6][t >> 12].');
    const index = expr();
    need(']', 'Missing "]".');
    if (!bytes.length) fail('This list is empty.', tok);
    const c = constOf(index);
    return c !== undefined ? num(bytes[c % bytes.length]) : node('table', [index], bytes.join());
  }
  function postfix() {
    const tok = toks[i++];
    if (tok.kind === 'num') {
      if (/^0[xX]/.test(tok.text) ? false : /[.eE]/.test(tok.text)) fail('Only whole numbers work here. For t * 1.5, write t * 3 / 2 or t * 3 >> 1.', tok);
      const v = Number(tok.text);
      if (v > 0xFFFFFFFF) fail('This number is too big (the most is 4294967295).', tok);
      return num(v);
    }
    if (tok.kind === 'str') return table([...tok.text.slice(1, -1)].map((ch) => ch.charCodeAt(0) & 255), tok);
    if (tok.kind === 'name') {
      if (is('(')) {
        if (Object.hasOwn(PATTERNS, tok.text)) { ++i; return pattern(tok); }
        const n = Object.hasOwn(FUNCS, tok.text) ? FUNCS[tok.text] : 0;
        if (!n) fail(['sin', 'cos', 'tan'].includes(tok.text) ? `There is no ${tok.text}(). tri(x) is a smooth wave: a triangle.` : `There is no ${tok.text}() here.`, tok);
        ++i;
        const args = [];
        if (!is(')')) do args.push(expr()); while (take(','));
        need(')', `Missing ")" after ${tok.text}(...`);
        if (args.length !== n) fail(`${tok.text}() takes ${n === 1 ? 'one value' : 'two values'}, not ${args.length}.`, tok);
        return make(tok.text, ...args);
      }
      if (!env.has(tok.text)) fail(texts.has(tok.text) ? `${tok.text} is a pattern: use it in tune(), beat() or play().` : Object.hasOwn(PATTERNS, tok.text) ? `${tok.text} needs its pattern in brackets, for example ${tok.text}("...", t >> 11).` : Object.hasOwn(FUNCS, tok.text) ? `${tok.text} needs its value in brackets: ${tok.text}(...).` : `"${tok.text}" isn't defined. Use t, a, b, c, clk, other, or give it a value first: ${tok.text} = ...;`, tok);
      return env.get(tok.text);
    }
    if (tok.text === '(') {
      const r = expr();
      need(')', 'Missing ")".');
      return r;
    }
    if (tok.text === '[') {
      const bytes = [];
      if (!is(']')) do {
        const at = peek(), v = constOf(expr());
        if (v === undefined || v > 255) fail('The items in a list must be plain numbers from 0 to 255.', at);
        bytes.push(v);
      } while (take(','));
      need(']', 'Missing "]" at the end of the list.');
      return table(bytes, tok);
    }
    return fail(tok.kind === 'end' ? (toks.length > 1 ? 'The equation ends too soon.' : 'Write an equation, for example t & t >> 8.') : `A value is missing before "${tok.text}".`, tok);
  }

  // name = value; name = value; ... ; the equation itself
  let result;
  for (;;) {
    if (peek().kind === 'name' && ['let', 'const', 'var', 'int', 'return'].includes(peek().text)) ++i;
    if (peek().kind === 'name' && toks[i + 1].kind === 'op' && toks[i + 1].text === '=') {
      const name = toks[i];
      if (Object.hasOwn(FUNCS, name.text)) fail(`${name.text} is a built-in function: pick another name.`, name);
      i += 2;
      if (peek().kind === 'str' && toks[i + 1].kind === 'op' && [';', ','].includes(toks[i + 1].text)) {
        const p = toks[i++], text = p.text.slice(1, -1);
        try { parsePattern(text); } catch (e) { if (!(e instanceof PatternError)) throw e; if (!/^\s*([a-g][#b]?[0-9]?\s+)?[a-z]{4,}\s*$/i.test(text)) throw new EquationError(e.message, p.at + 1 + e.at, e.length); }
        texts.set(name.text, text); env.delete(name.text);
      } else { env.set(name.text, expr()); texts.delete(name.text); }
      if (!take(';') && !take(',')) fail(peek().kind === 'end' ? 'After the last "name = value;" write the equation itself.' : 'Put a ";" between steps.', peek());
      continue;
    }
    result = expr();
    take(';');
    if (peek().kind !== 'end') fail(is(')') ? 'There is a ")" too many.' : is('=') ? 'Only a plain name can go before "=".' : 'Something is missing here: an operator such as + or &, or a ";" before a new step.', peek());
    break;
  }

  // Only what the result needs, in order.
  const used = new Set();
  const visit = (n) => { if (!used.has(n)) { used.add(n); nodes[n].args.forEach(visit); } };
  visit(result);
  const list = [...used].sort((x, y) => x - y);
  const last = new Map();
  for (const n of list) for (const a of nodes[n].args) last.set(a, n);
  last.set(result, Infinity);

  const whole = { at: 0, text: src };
  const reg = new Map(), consts = [], ops = [], bytes = [], tableAt = {}, tableIndex = new Map();
  for (const n of list) {
    if (nodes[n].op === 'var') reg.set(n, nodes[n].extra);
    if (nodes[n].op === 'const') { reg.set(n, LIMITS.vars + consts.length); consts.push(nodes[n].extra); }
  }
  if (consts.length > LIMITS.consts) fail(`Too many different numbers: ${consts.length}, and the most is ${LIMITS.consts}.`, whole);
  const free = [];
  for (let r = LIMITS.regs - 1; r >= LIMITS.vars + consts.length; --r) free.push(r);
  let cycles = 40;
  const emit = (op, d, x, y = 0) => { ops.push((CODE[op] | d << 8 | x << 16 | y << 24) >>> 0); cycles += cyclesOf(op); };
  for (const n of list) {
    const { op, args, extra } = nodes[n];
    if (op === 'var' || op === 'const') continue;
    const at = args.map((a) => reg.get(a));
    const release = () => new Set(args).forEach((a) => { if (last.get(a) === n && !['var', 'const'].includes(nodes[a].op)) free.push(reg.get(a)); });
    if (op !== 'select') release();   // the result may reuse a register it reads; select writes before it reads
    const d = free.pop();
    if (d === undefined) fail('This equation keeps too many values at once. Split it or make it shorter.', whole);
    if (op === 'select') {
      emit('move', d, at[0]);
      emit('select', d, at[1], at[2]);
      release();
    } else if (op === 'table') {
      if (!tableIndex.has(extra)) {
        const items = extra.split(',').map(Number);
        tableIndex.set(extra, bytes.length);
        tableAt[bytes.length] = items;
        bytes.push(items.length, ...items);
      }
      emit('table', d, at[0], tableIndex.get(extra));
    } else if (op === 'in') {
      emit('in', d, 0, extra);
    } else {
      emit(op, d, at[0], at[1] ?? 0);
    }
    reg.set(n, d);
  }
  if (bytes.length > LIMITS.table) throw Object.assign(new EquationError(`The lists and patterns are too long together: ${bytes.length} items, and the most is about ${LIMITS.table}. Shorten one, or use the same one twice.`, 0, src.length), { listsFull: true });
  if (ops.length > LIMITS.ops || cycles > LIMITS.cycles) fail(`Too much work for the module: ${Math.round(100 * cycles / LIMITS.cycles)}% of the limit. Make it shorter.`, whole);
  return { ops, consts, table: bytes, tableAt, result: reg.get(result), cycles,
    clk: list.includes(pulse), other: list.includes(env0.other) };
}

// ---- the file ----------------------------------------------------------------------------------------------

export function crc32(bytes) {
  let c = 0xFFFFFFFF;
  for (const b of bytes) { c ^= b; for (let k = 0; k < 8; ++k) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1)); }
  return ~c >>> 0;
}

const ascii = (s) => s.normalize('NFKD').replace(/[^\x20-\x7e]/g, '').slice(0, LIMITS.name);

/** set: { name, eqs: 16 x { name, src, lo: [a, b, c], hi: [a, b, c] } } -> the flash image. Throws if one doesn't compile. */
export function makeImage(set) {
  if (set.eqs.length !== 16) throw new Error('A set has 16 equations.');
  const source = new TextEncoder().encode(JSON.stringify({ v: 1, name: set.name, eqs: set.eqs.map(({ name, src, lo, hi }) => ({ name, src, lo, hi })) }));
  const img = new Uint8Array(HEADER + 16 * PROGRAM + source.length), v = new DataView(img.buffer);
  if (img.length > MAX_BYTES) throw new Error('This set is too big for the module.');
  set.eqs.forEach((e, k) => {
    const p = compile(e.src), at = HEADER + k * PROGRAM;
    img.set(new TextEncoder().encode(ascii(e.name)), at);
    img.set([...e.lo, ...e.hi, p.consts.length, p.ops.length, p.table.length, p.result], at + 16);
    p.consts.forEach((x, j) => v.setUint32(at + 28 + 4 * j, x, true));
    p.ops.forEach((x, j) => v.setUint32(at + 156 + 4 * j, x, true));
    img.set(p.table, at + 604);
  });
  img.set(source, HEADER + 16 * PROGRAM);
  img.set([0x42, 0x42, 0x45, 0x31]);   // BBE1
  v.setUint16(4, 1, true); v.setUint16(6, 16, true); v.setUint32(8, PROGRAM, true); v.setUint32(12, source.length, true);
  v.setUint32(16, crc32(img.subarray(HEADER)), true);
  return img;
}

/** The image as a .uf2 that the RP2350 drive writes at 1 MB, leaving the firmware and settings alone. */
export function makeUf2(img) {
  const n = Math.ceil(img.length / 256), out = new Uint8Array(n * 512), v = new DataView(out.buffer);
  for (let b = 0; b < n; ++b) {
    const at = b * 512;
    [0x0A324655, 0x9E5D5157, 0x2000, FLASH + b * 256, 256, b, n, 0xE48BFF57].forEach((x, k) => v.setUint32(at + 4 * k, x, true));
    out.fill(0xFF, at + 32, at + 288);
    out.set(img.subarray(b * 256, b * 256 + 256), at + 32);
    v.setUint32(at + 508, 0x0AB16F30, true);
  }
  return out;
}

/** Reads the equations back out of a .uf2 made here. */
export function readUf2(uf2) {
  const bad = () => new Error("This isn't an equation file from this page.");
  const v = new DataView(uf2.buffer, uf2.byteOffset, uf2.byteLength);
  if (!uf2.length || uf2.length % 512) throw bad();
  const img = new Uint8Array(uf2.length / 2);
  for (let b = 0; b * 512 < uf2.length; ++b) {
    if (v.getUint32(b * 512, true) !== 0x0A324655 || v.getUint32(b * 512 + 12, true) !== FLASH + b * 256) throw bad();
    img.set(uf2.subarray(b * 512 + 32, b * 512 + 288), b * 256);
  }
  const h = new DataView(img.buffer);
  if (h.getUint32(0, true) !== 0x31454242 || h.getUint32(8, true) !== PROGRAM) throw bad();
  const start = HEADER + 16 * PROGRAM, end = start + h.getUint32(12, true);
  if (end > img.length || crc32(img.subarray(HEADER, end)) !== h.getUint32(16, true)) throw new Error('This file is damaged.');
  return checkSet(JSON.parse(new TextDecoder().decode(img.subarray(start, end))));
}

/** Equations from a file or the browser's storage: anything of the wrong shape is put right or refused. */
export function checkSet(s) {
  if (!s || !Array.isArray(s.eqs) || s.eqs.length !== 16) throw new Error('This file has no set of 16 equations.');
  return { name: String(s.name ?? 'My equations').slice(0, 40), eqs: s.eqs.map(checkEquation) };
}
export function checkEquation(e) {
  const byte = (x) => Math.max(0, Math.min(255, Math.round(Number(x) || 0)));
  const lo = [0, 1, 2].map((k) => byte(e?.lo?.[k])), hi = [0, 1, 2].map((k) => byte(e?.hi?.[k]));
  return { name: String(e?.name ?? '').slice(0, LIMITS.name), src: String(e?.src ?? 't').slice(0, LIMITS.source), lo, hi: hi.map((h, k) => Math.max(h, lo[k])) };
}
