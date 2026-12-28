// Notes and rhythms written as text: tune("c3 e3 [g3 a3] ~", t >> 11), beat("x..x", t >> 11) and friends.
// The page turns them into short lists and operations the module already has, so any firmware that plays custom
// equations plays these. No DOM here: web/test.mjs runs this too.
//
// Steps are separated by spaces (not needed between x . o ~). [a b] shares one step, a*3 repeats within the step,
// ~ or . is a rest, x a hit, o a soft one. | is ignored: use it as a bar line.

/** What the compiler lends: make(op, ...nodes), num(value), table(bytes, node), pack (lists are short of room), clockOf(node) -> [x, n] of x >> n, fail(message). */
export const PATTERNS = {
  tune: { args: 1, text: true }, beat: { args: 1, text: true }, play: { args: 1, text: true }, scale: { args: 1, text: true },
  euclid: { args: 3, text: false },
};

const NOTE = { c: 0, d: 2, e: 4, f: 5, g: 7, a: 9, b: 11 };
const SCALES = {
  major: [0, 2, 4, 5, 7, 9, 11], minor: [0, 2, 3, 5, 7, 8, 10], dorian: [0, 2, 3, 5, 7, 9, 10], phrygian: [0, 1, 3, 5, 7, 8, 10],
  lydian: [0, 2, 4, 6, 7, 9, 11], mixolydian: [0, 2, 4, 5, 7, 9, 10], harmonic: [0, 2, 3, 5, 7, 8, 11],
  pentatonic: [0, 2, 4, 7, 9], blues: [0, 3, 5, 6, 7, 10], whole: [0, 2, 4, 6, 8, 10], chromatic: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11],
};
const OCTAVES = 3, SOFT = 110, MAX_CELLS = 64;

// c3 = t * 4, so that tunes agree with plain multiples of t. A note is t * mult >> shift, mult 128..242.
const mult = (note) => Math.round(128 * 2 ** ((note % 12) / 12)), shift = (note) => 8 - Math.floor(note / 12);

export class PatternError extends Error {
  constructor(message, at, length = 1) { super(message); this.at = at; this.length = length; }
}
const noteOf = (m) => NOTE[m[1].toLowerCase()] + (m[2] === '#' ? 1 : m[2] ? -1 : 0) + 12 * (m[3] === undefined ? 3 : +m[3]);

const lcm = (a, b) => { let x = a, y = b; while (y) [x, y] = [y, x % y]; return (a / x) * b; };

/** -> { grid: cells per step, cells: [{ note, level, length }] }. level 0 = rest; length: cells in the note this cell is in. */
export function parsePattern(text) {
  let i = 0;
  const re = /\s+|\||([a-gA-G])(#|b)?([0-9])?|[xXoO.~]|[[\]]|\*(\d+)/y;
  const toks = [];
  while (i < text.length) {
    re.lastIndex = i;
    const m = re.exec(text);
    if (!m) throw new PatternError(`"${text[i]}" isn't used in patterns. Use notes such as c3, x and o for hits, and ~ or . for a rest.`, i);
    if (m[0].trim() && m[0] !== '|') toks.push({ m, at: i, text: m[0] });
    i = re.lastIndex;
  }
  let k = 0;
  function list(open) {
    const items = [];
    for (;;) {
      const tok = toks[k++];
      if (!tok) { if (open) throw new PatternError('Missing "]" in the pattern.', open.at); break; }
      if (tok.text === ']') { if (open) break; throw new PatternError('There is a "]" too many in the pattern.', tok.at); }
      if (tok.m[4] !== undefined) {
        const n = +tok.m[4];
        if (!items.length) throw new PatternError('A "*" needs a note or hit before it.', tok.at);
        if (n < 1 || n > 16) throw new PatternError('Repeat between 1 and 16 times.', tok.at, tok.text.length);
        items.push({ items: Array(n).fill(items.pop()) });
      } else if (tok.text === '[') items.push(list(tok));
      else if (tok.m[1]) {
        const note = noteOf(tok.m);
        if (note < 0 || note > 107) throw new PatternError('Notes go from c0 to b8.', tok.at, tok.text.length);
        items.push({ note, level: 255 });
      } else items.push({ level: /x/i.test(tok.text) ? 255 : /o/i.test(tok.text) ? SOFT : 0 });
    }
    if (!items.length) throw new PatternError(open ? 'These brackets are empty.' : 'This pattern is empty.', open ? open.at : 0);
    return { items };
  }
  const top = list(null).items;
  const size = (x) => (x.items ? x.items.length * x.items.map(size).reduce(lcm, 1) : 1);
  const grid = top.map(size).reduce(lcm, 1), cells = [];
  if (grid * top.length > MAX_CELLS * 4) throw new PatternError('This pattern is too long or too finely divided.', 0, text.length);
  const lay = (x, length) => {
    if (x.items) for (const y of x.items) lay(y, length / x.items.length);
    else for (let j = 0; j < length; ++j) cells.push({ note: x.note, level: x.level, length });
  };
  for (const x of top) lay(x, grid);
  return { grid, cells };
}

const shortest = (list) => {   // the shortest loop that gives the same list
  for (let n = 1; n < list.length; ++n) if (list.length % n === 0 && list.every((x, i) => x === list[i % n])) return list.slice(0, n);
  return list;
};

/** Builds a pattern function's nodes. args: nodes; text: the pattern, if the function takes one. */
export function buildPattern(name, text, args, c) {
  const { make, num, fail } = c;
  const t = c.t;
  const list = (items, index) => { const s = shortest(items); return s.length === 1 ? num(s[0]) : c.table(s, index); };
  const flag = (items, index) => {   // a long on/off list as the bits of one number, to save room in the lists
    const s = shortest(items), n = s.length;
    if (n < (c.pack ? 4 : 16) || n > 32 || n & (n - 1)) return list(items, index);
    return make('&', make('>>', num(s.reduce((sum, x, k) => sum + x * 2 ** k, 0)), make('&', index, num(n - 1))), num(1));
  };
  const pitch = (notes, index) => make('>>', make('*', t, list(notes.map(mult), index)), list(notes.map(shift), index));

  if (name === 'scale') {
    const m = /^\s*(?:([a-g])(#|b)?([0-9])?\s+)?([a-z]+)\s*$/i.exec(text), steps = m && Object.hasOwn(SCALES, m[4].toLowerCase()) && SCALES[m[4].toLowerCase()];
    if (!steps) fail(`Write a scale as "c3 minor". The scales are ${Object.keys(SCALES).join(', ')}.`);
    const root = m[1] ? noteOf(m.slice(0, 4)) : 36, notes = [];
    for (let o = 0; o < OCTAVES; ++o) for (const s of steps) notes.push(root + 12 * o + s);
    if (root < 0 || notes.at(-1) > 107) fail('This scale goes too high: start it no higher than c6.');
    return pitch(notes, args[0]);
  }

  const clock = args.at(-1), split = c.clockOf(clock);
  const needClock = (why) => split ?? fail(`${why} needs a plain clock such as t >> 11 or clk.`);
  const sped = (n) => make('*', split[0], num(n));

  if (name === 'euclid') {
    const [hits, steps] = args, h = c.constOf(hits), n = c.constOf(steps);
    const [x, bits] = needClock('euclid()');
    const env = make('decay', x, bits);
    if (h !== undefined && n !== undefined && n >= 1 && n <= 32) return make('select', flag(Array.from({ length: n }, (_, i) => +((i * h) % n < h)), clock), env, num(0));
    return make('select', make('<', make('%', make('*', make('%', clock, steps), hits), steps), hits), env, num(0));
  }

  const { grid, cells } = parsePattern(text);
  if (grid > 1) needClock('A pattern with [ ] or *');
  const index = grid > 1 ? make('>>', sped(grid), split[1]) : clock;

  const tune = () => {
    const first = cells.filter((x) => x.level && x.note === undefined).length;
    if (first || !cells.some((x) => x.note !== undefined)) fail(`${name}() needs notes, for example ${name}("c3 e3 g3", t >> 11). For x and o, use beat().`);
    let last = cells.findLast((x) => x.note !== undefined).note;   // a rest keeps the note before it, so its tail stays in tune
    return pitch(cells.map((x) => (last = x.note ?? last)), index);
  };
  const beat = () => {
    const [, bits] = needClock(`${name}()`);
    // Every note falls from 255 to 0 over its own length.
    const lengths = [...new Set(cells.filter((x) => x.level).map((x) => x.length))];
    if (!lengths.length) return num(0);
    const power = lengths.every((n) => Number.isInteger(Math.log2(n)));
    const own = (x) => (x.level ? x.length : lengths[0]);
    let env;
    if (lengths.length > 1 && power) env = make('decay', sped(grid), make('+', bits, list(cells.map((x) => Math.log2(own(x))), index)));
    else {
      env = make('decay', sped(grid / lengths[0]), bits);
      for (const n of lengths.slice(1)) env = make('select', flag(cells.map((x) => +(own(x) === n)), index), make('decay', sped(grid / n), bits), env);
    }
    const levels = cells.map((x) => x.level);
    if (levels.includes(SOFT)) return make('>>', make('*', env, list(levels.map((x) => (x === 255 ? 128 : x === SOFT ? SOFT >> 1 : 0)), index)), num(7));
    return make('select', flag(levels.map((x) => +(x > 0)), index), env, num(0));
  };
  if (name === 'tune') return tune();
  if (name === 'beat') return beat();
  return make('vca', tune(), beat());
}
