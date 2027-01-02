import { compile, run, makeRegs, makeImage, makeUf2, readUf2, checkSet, checkEquation, LIMITS } from './compiler.js';
import { toHash, fromHash } from './share.js';
import { ORIGINALS, GLITCHSTORM, MIXED, CLOCKED, LISTENING, EXTRAS, WAVEFORMS, DRONE } from './sets.js';

const SETS = { o: ORIGINALS, g: GLITCHSTORM, m: MIXED, k: CLOCKED, x: EXTRAS, w: WAVEFORMS, l: LISTENING };

const $ = (id) => document.getElementById(id);
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const clone = (x) => JSON.parse(JSON.stringify(x));
const KEY = 'bytebeat-equations', LIBRARY = 'bytebeat-library';

// ---- state, undo and saving ----
let set, at = 0;
let shared = null;   // looking at a link: { mine, at }. Nothing is written over the person's own set until they say so
const past = [], future = [];
let lastEdit = '', lastTime = 0;
const readMine = () => { try { return checkSet(JSON.parse(localStorage.getItem(KEY))); } catch { return null; } };
set = readMine() ?? { ...clone(ORIGINALS), name: 'My equations' };

/** Every edit goes through here. Typing in one field within two seconds is one undo step. */
function edit(what, change) {
  const now = Date.now();
  $('toast').hidden = true;   // its Undo is for the edit before
  if (what !== lastEdit || now - lastTime > 2000) { past.push(JSON.stringify({ set, at })); if (past.length > 200) past.shift(); }
  lastEdit = what; lastTime = now;
  future.length = 0;
  change(set.eqs[at]);
  save();
}
function save() {
  if (shared) return;
  try { localStorage.setItem(KEY, JSON.stringify(set)); } catch { $('saved').textContent = "This browser isn't keeping your work: download the file to save it."; }
}
function travel(from, to) {
  if (!from.length) return;
  to.push(JSON.stringify({ set, at }));
  ({ set, at } = JSON.parse(from.pop()));
  lastEdit = '';
  save();
  show();
}

let toastTimer;
function toast(text, undo) {
  $('toast').textContent = text; $('toast').hidden = false;
  if (undo) {
    const b = el('button', { type: 'button', textContent: 'Undo' });
    b.addEventListener('click', () => { $('toast').hidden = true; undo(); });
    $('toast').append(b);
  }
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { $('toast').hidden = true; }, undo ? 9000 : 5000);
}

// ---- knobs ----
const KNOBS = ['A', 'B', 'C', 'PITCH'];
const knobs = [0.5, 0.5, 0.5, 5 / 7];   // PITCH: 8192 steps of t per second
const outputs = KNOBS.map((name, k) => {
  const out = el('output'), input = el('input', { type: 'range', min: 0, max: 1, step: 0.002, value: knobs[k], id: `knob${name}` });
  input.addEventListener('input', () => { knobs[k] = +input.value; refresh(); });
  $('knobs').append(el('label', { className: 'knob' }, name, out, input));
  return out;
});
// Shown only for equations that use them: the pulses at CLOCK, and what the other channel plays.
const clock = el('input', { type: 'range', min: 0.5, max: 16, step: 0.5, value: 4, id: 'knobClock' }), clockOut = el('output');
const clockRow = el('label', { className: 'knob', hidden: true }, 'CLOCK', clockOut, clock);
const other = el('select', { id: 'other' }), otherRow = el('label', { className: 'otherRow', hidden: true }, 'Other channel plays', other);
clock.addEventListener('input', () => refresh());
other.addEventListener('change', () => { sendProgram(); refresh(); });
$('knobs').append(clockRow, otherRow);
const drone = { prog: compile(DRONE), knobs: { a: 0, b: 0, c: 0 } };
/** The other channel: the chosen equation, with the knobs where they are now. */
function otherChannel() {
  const e = other.value === '' ? null : set.eqs[+other.value], prog = e && tryCompile(e.src).prog;
  if (!prog) return drone;
  const [a, b, c] = [0, 1, 2].map((k) => e.lo[k] + Math.round(knobs[k] * (e.hi[k] - e.lo[k])));
  return { prog, knobs: { a, b, c } };
}
const values = () => {
  const e = set.eqs[at];
  const [a, b, c] = [0, 1, 2].map((k) => e.lo[k] + Math.round(knobs[k] * (e.hi[k] - e.lo[k])));
  return { a, b, c, rate: 2 ** (8 + 7 * knobs[3]), clock: +clock.value };
};

// ---- the picture: 131072 steps of t, top to bottom and then left to right ----
const ctx = $('picture').getContext('2d'), W = 256, H = 128, SPAN = W * 512;
const image = ctx.createImageData(W, H);
let playT = 0, drawnFor = '';
function draw() {
  const base = Math.floor(playT / SPAN) * SPAN, v = values();
  const key = `${at}|${good?.id}|${v.a}|${v.b}|${v.c}|${base}|${good?.prog.clk ? v.clock / v.rate : ''}|${good?.prog.other ? other.value : ''}`;
  if (good && key !== drawnFor) {
    drawnFor = key;
    const regs = makeRegs(good.prog), B = good.prog.other ? otherChannel() : null, regsB = B && makeRegs(B.prog);
    const tick = 256 * v.clock / v.rate;
    for (let x = 0; x < W; ++x)
      for (let y = 0; y < H; ++y) {
        const t = (base + x * 512 + y * 4) >>> 0, fine = Math.floor(t * tick);
        const heard = B ? run(B.prog, regsB, t, B.knobs.a, B.knobs.b, B.knobs.c, fine, 128) : 0;
        const s = run(good.prog, regs, t, v.a, v.b, v.c, fine, heard) / 255, i = 4 * (y * W + x);
        // near-black, through the panel's red, to its cream
        const mix = (p, q, r) => (s < 0.5 ? p + (q - p) * 2 * s : q + (r - q) * (2 * s - 1));
        image.data.set([mix(18, 196, 243), mix(6, 49, 239), mix(5, 42, 228), 255], i);
      }
  }
  ctx.putImageData(image, 0, 0);
  if (playing) { ctx.fillStyle = '#fff'; ctx.fillRect(Math.floor((playT - base) / 512), 0, 1, H); }
}

// ---- sound ----
let audio, node, playing = false, starting = false;
async function togglePlay() {
  if (starting) return;
  if (playing) { playing = false; audio.suspend(); } else {
    starting = true;
    try {
      if (!node) {
        audio = new AudioContext();
        await audio.audioWorklet.addModule('player.js');
        node = new AudioWorkletNode(audio, 'bytebeat', { numberOfInputs: 0, outputChannelCount: [1] });
        node.port.onmessage = ({ data }) => { if (playing) { playT = data; requestAnimationFrame(draw); } };
        // Off with the DC, and not too loud: raw bytebeat is as loud as sound gets.
        node.connect(new BiquadFilterNode(audio, { type: 'highpass', frequency: 12 })).connect(new GainNode(audio, { gain: 0.3 })).connect(audio.destination);
      }
      sendProgram();
      await audio.resume();
      playing = true;
    } catch (e) {
      node = undefined;
      toast(`The sound didn't start: ${e.message}`);
    } finally { starting = false; }
  }
  $('play').textContent = playing ? 'Stop' : 'Play';
  draw();
}
const sendProgram = (restart) => {
  const { prog: progB, knobs: knobsB } = otherChannel();
  node?.port.postMessage({ prog: good?.prog, knobs: values(), progB, knobsB, restart });
};

// ---- the selected equation ----
let good, count = 0;   // the last version that compiled: it keeps playing while you type
function tryCompile(src) {
  try { return { prog: compile(src) }; } catch (e) { if (!Number.isFinite(e.at)) throw e; return { error: e }; }
}
function refresh() {
  const v = values();
  [v.a, v.b, v.c].forEach((x, k) => { outputs[k].textContent = x; });
  outputs[3].textContent = `${v.rate < 1000 ? Math.round(v.rate) + ' Hz' : (v.rate / 1000).toFixed(1) + ' kHz'}`;
  clockOut.textContent = `${v.clock} a second`;
  node?.port.postMessage({ knobs: v, knobsB: otherChannel().knobs });
  draw();
}
function check() {
  const { prog, error } = tryCompile(set.eqs[at].src);
  $('src').setAttribute('aria-invalid', !!error);
  $('message').className = error ? 'bad' : '';
  if (error) {
    const line = set.eqs[at].src.slice(0, error.at).split('\n').length;
    $('message').textContent = `${set.eqs[at].src.includes('\n') ? `Line ${line}: ` : ''}${error.message}`;
    const go = el('button', { type: 'button', textContent: 'Show me' });
    go.addEventListener('click', () => { $('src').focus(); $('src').setSelectionRange(error.at, error.at + error.length); });
    $('message').append(go);
  } else {
    good = { prog, id: ++count };
    clockRow.hidden = !prog.clk; otherRow.hidden = !prog.other;
    $('message').textContent = `Ready. Uses about ${Math.max(1, Math.round(100 * prog.cycles / LIMITS.cycles))}% of what the module can work out per sample.`;
    sendProgram();
  }
  refresh();
  list();
}

function list() {
  // Which equations need the newer firmware, and what `other` can be.
  const listening = set.eqs.some((e) => { const { prog } = tryCompile(e.src); return prog?.clk || prog?.other; });
  $('needsNew').hidden = !listening;
  const was = other.value;
  other.replaceChildren(el('option', { value: '', textContent: `A plain tone (${DRONE})` }),
    ...(set.eqs.length === 16 ? set.eqs.map((e, k) => el('option', { value: k, textContent: `${k} ${e.name || 'No name'}` })) : []));
  other.value = [...other.options].some((o) => o.value === was) ? was : '';
  $('undo').disabled = !past.length; $('redo').disabled = !future.length;
  if (set.eqs.length === 16) [...$('list').children].forEach((li, k) => {
    const [n, title, state] = li.firstChild.children, e = set.eqs[k], bad = !!tryCompile(e.src).error;
    n.textContent = k;
    title.textContent = e.name || 'No name';
    state.textContent = bad ? 'Error' : '';
    if (k === at) li.firstChild.setAttribute('aria-current', 'true'); else li.firstChild.removeAttribute('aria-current');
  });
}
for (let k = 0; k < 16; ++k) {
  const b = el('button', { type: 'button' }, el('span', { className: 'n' }), el('span', { className: 'title' }), el('span', { className: 'bad' }));
  b.addEventListener('click', () => { at = k; lastEdit = ''; show(); });
  $('list').append(el('li', {}, b));
}

const rangeInputs = ['A', 'B', 'C'].map((name, k) => {
  const pair = ['lo', 'hi'].map((end) => {
    const i = el('input', { type: 'number', min: 0, max: 255, id: `${end}${name}` });
    i.setAttribute('aria-label', `${name} at ${end === 'lo' ? 'left' : 'right'}`);
    i.addEventListener('change', () => {
      edit(`${end}${k}`, (e) => {
        e[end][k] = Math.max(0, Math.min(255, Math.round(+i.value || 0)));
        if (e.lo[k] > e.hi[k]) e[end === 'lo' ? 'hi' : 'lo'][k] = e[end][k];
      });
      show();
    });
    return i;
  });
  $('ranges').append(el('div', { className: 'range' }, el('b', { textContent: name }), pair[0], 'to', pair[1]));
  return pair;
});

/** Puts the state on the page. */
function show() {
  const e = set.eqs[at];
  $('setName').value = set.name;
  $('nameLabel').textContent = set.eqs.length === 1 ? 'Name' : `Name of equation ${at}`;
  $('name').value = e.name;
  if ($('src').value !== e.src) $('src').value = e.src;
  rangeInputs.forEach(([lo, hi], k) => { lo.value = e.lo[k]; hi.value = e.hi[k]; });
  check();
}

$('src').addEventListener('input', () => { edit(`src${at}`, (e) => { e.src = $('src').value; }); check(); });
$('name').addEventListener('input', () => { edit(`name${at}`, (e) => { e.name = $('name').value; }); list(); });
$('setName').addEventListener('input', () => { edit('setName', () => { set.name = $('setName').value; }); list(); });
$('undo').addEventListener('click', () => travel(past, future));
$('redo').addEventListener('click', () => travel(future, past));
$('play').addEventListener('click', togglePlay);
$('restart').addEventListener('click', () => { playT = 0; sendProgram(true); draw(); });
$('src').addEventListener('keydown', (e) => { if (e.key === 'Enter' && (e.metaKey || e.ctrlKey)) { e.preventDefault(); togglePlay(); } });

for (const [key, s] of Object.entries(SETS))
  $('replace').append(el('optgroup', { label: s.name }, ...s.eqs.map((e, k) => el('option', { value: `${key}${k}`, textContent: e.name }))));
$('replace').addEventListener('change', () => {
  const v = $('replace').value;
  $('replace').value = '';
  if (!v) return;
  lastEdit = '';
  edit('replace', () => { set.eqs[at] = clone(SETS[v[0]].eqs[+v.slice(1)]); });
  show();
});
$('startFrom').addEventListener('change', () => {
  const s = SETS[$('startFrom').value];
  $('startFrom').value = '';
  if (!s) return;
  lastEdit = '';
  edit('startFrom', () => { set.eqs = clone(s.eqs); });
  show();
  toast(`All 16 equations are now ${s.name}. Undo brings yours back.`);
});

// ---- files ----
$('download').addEventListener('click', () => {
  const bad = set.eqs.findIndex((e) => tryCompile(e.src).error);
  if (bad >= 0) { at = bad; show(); $('src').focus(); toast(`Equation ${bad} has a mistake. Fix it first, then download.`); return; }
  const name = (set.name.replace(/[^\w -]+/g, '').trim() || 'My equations') + '.uf2';
  const url = URL.createObjectURL(new Blob([makeUf2(makeImage(set))], { type: 'application/octet-stream' }));
  el('a', { href: url, download: name }).click();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
  toast(`Downloaded ${name}`);
});
async function openFile(f) {
  try {
    if (f.size > 1 << 20) throw new Error("This isn't an equation file from this page.");
    const next = readUf2(new Uint8Array(await f.arrayBuffer()));
    lastEdit = '';
    edit('open', () => { set = next; });
    at = 0;
    show();
    toast(`Opened ${set.name}. Undo brings the last set back.`);
  } catch (e) { toast(e.message); }
}
$('open').addEventListener('click', () => $('file').click());
$('file').addEventListener('change', () => { const [f] = $('file').files; $('file').value = ''; if (f) openFile(f); });
addEventListener('dragover', (e) => { if (e.dataTransfer.types.includes('Files')) e.preventDefault(); });
addEventListener('drop', (e) => { const [f] = e.dataTransfer.files; if (f) { e.preventDefault(); openFile(f); } });

// ---- library: { sets: [set], eqs: [equation] }, newest first, one of each name ----
function readLibrary() {
  let raw;
  try { raw = JSON.parse(localStorage.getItem(LIBRARY)); } catch { /* none, or not readable */ }
  const good = (list, fn) => (Array.isArray(list) ? list : []).flatMap((x) => { try { return [fn(x)]; } catch { return []; } });
  return { sets: good(raw?.sets, checkSet), eqs: good(raw?.eqs, checkEquation) };
}
/** Reads the library afresh, since another tab may have changed it, and writes it back. False if that failed. */
function changeLibrary(change, message) {
  const lib = readLibrary(), before = clone(lib);
  change(lib);
  try { localStorage.setItem(LIBRARY, JSON.stringify(lib)); } catch {
    toast("This browser couldn't save it: its storage is full or turned off. Download the set instead.");
    return false;
  }
  showLibrary();
  toast(message, () => { try { localStorage.setItem(LIBRARY, JSON.stringify(before)); } catch { toast("Couldn't undo that."); } showLibrary(); });
  return true;
}
function keep(kind, item) {
  const x = clone(item);
  x.name = x.name.trim() || (kind === 'sets' ? 'My equations' : 'No name');
  const had = readLibrary()[kind].some((y) => y.name === x.name);
  return changeLibrary((lib) => { lib[kind] = [x, ...lib[kind].filter((y) => y.name !== x.name)]; },
    had ? `Saved, in place of the last ${x.name}.` : `Saved ${x.name} to your library.`);
}
function showLibrary() {
  const lib = readLibrary();
  $('libraryEmpty').hidden = !!(lib.sets.length + lib.eqs.length);
  for (const [box, kind, verb] of [['savedSets', 'sets', 'Open'], ['savedEqs', 'eqs', 'Use']]) {
    $(box).hidden = !lib[kind].length;
    $(box).querySelector('ul').replaceChildren(...lib[kind].map((x) => {
      const button = (text, fn) => {
        const b = el('button', { type: 'button', textContent: text });
        b.setAttribute('aria-label', `${text}: ${x.name}`);
        b.addEventListener('click', fn);
        return b;
      };
      return el('li', {}, el('span', { textContent: x.name }),
        button(verb, () => {
          lastEdit = '';
          edit('library', () => { if (kind === 'sets') set = clone(x); else set.eqs[at] = clone(x); });
          if (kind === 'sets') at = 0;
          show();
          toast(kind === 'sets' ? `Opened ${x.name}.` : `${x.name} is now equation ${at}.`, () => travel(past, future));
        }),
        button('Copy link', () => copyLink(x)),
        button('Delete', () => changeLibrary((l) => { l[kind] = l[kind].filter((y) => y.name !== x.name); }, `Deleted ${x.name}.`)));
    }));
  }
}
$('saveSet').addEventListener('click', () => keep('sets', set));
$('saveEq').addEventListener('click', () => keep('eqs', set.eqs[at]));

// ---- share links ----
async function copyLink(x) {
  const bad = (x.eqs ?? [x]).find((e) => tryCompile(e.src).error);
  if (bad) { toast(`${bad.name || 'An equation'} has a mistake. Fix it first, then share.`); return; }
  const link = toHash(x).then((h) => location.origin + location.pathname + h);
  try {
    // The promise goes in as it is: Safari only allows copying straight from the click.
    await navigator.clipboard.write([new ClipboardItem({ 'text/plain': link.then((s) => new Blob([s], { type: 'text/plain' })) })]);
    toast(`Copied a link to ${x.name || 'this equation'}.${x.eqs ? " It's long: if an app cuts it off, send the downloaded file instead." : ''}`);
  } catch { prompt('Copy this link:', await link); }
}
$('linkSet').addEventListener('click', () => copyLink(set));
$('linkEq').addEventListener('click', () => copyLink(set.eqs[at]));

function fresh() { past.length = future.length = 0; lastEdit = ''; good = undefined; }
async function openLink() {
  let x;
  try { x = await fromHash(location.hash); } catch (e) { toast(e.message); return; }
  if (!x) return;
  shared ??= { mine: set, at };
  fresh();
  $('toast').hidden = true;
  document.body.classList.add('viewing');
  const one = !x.eqs, name = x.name || 'No name';
  set = one ? { name: '', eqs: [x] } : x;
  at = 0;
  document.body.classList.toggle('one', one);
  $('shared').hidden = false;
  $('sharedTitle').textContent = `Shared ${one ? 'equation' : 'set'}: ${name}`;
  $('sharedText').textContent = 'Press Play to hear it. Your own set is safe. Changes you make here are lost unless you save them.';
  $('slotField').hidden = !one;
  $('sharedUse').textContent = one ? 'Put in my set' : 'Replace my set';
  const mine = readMine() ?? shared.mine;
  $('slot').replaceChildren(...mine.eqs.map((e, k) => el('option', { value: k, textContent: `${k} ${e.name}` })));
  show();
  scrollTo(0, 0);
}
function leave() {
  set = readMine() ?? shared.mine;
  at = shared.at;
  shared = null;
  fresh();
  history.replaceState(null, '', location.pathname + location.search);
  document.body.classList.remove('one', 'viewing');
  $('shared').hidden = true;
  show();
}
$('sharedLeave').addEventListener('click', leave);
$('sharedSave').addEventListener('click', () => (set.eqs.length === 1 ? keep('eqs', set.eqs[0]) : keep('sets', set)));
$('sharedUse').addEventListener('click', () => {
  const x = clone(set), slot = +$('slot').value, one = x.eqs.length === 1;
  leave();
  if (one) at = slot;
  edit('shared', () => { if (one) set.eqs[at] = x.eqs[0]; else set = x; });
  if (!one) at = 0;
  show();
  toast(one ? `${x.eqs[0].name || 'It'} is now equation ${slot}.` : `${set.name} is now your set.`, () => travel(past, future));
});
addEventListener('hashchange', openLink);

// Links open in new tabs, so two tabs are common: follow what the other one saves.
addEventListener('storage', (e) => {
  if (e.key === LIBRARY || e.key === null) showLibrary();
  if (e.key !== KEY || shared) return;
  const other = readMine();
  if (!other) return;
  past.push(JSON.stringify({ set, at }));
  future.length = 0; lastEdit = '';
  set = other;
  show();
});

for (const [code, text] of [
  ['t', 'Time. It counts up by one, and PITCH sets how fast.'],
  ['a  b  c', 'The three knobs, as whole numbers in the ranges above.'],
  ['+ - * / %', 'Arithmetic. % is the remainder: t % 100 counts to 99 and starts over.'],
  ['<< >>', 'Shifts. t >> 8 goes up once every 256 steps of t: use it for rhythm.'],
  ['& | ^ ~', 'And, or, exclusive or, and not, on the bits.'],
  ['x ? y : z', 'y if x is true, otherwise z. Compare with < > <= >= == !=, and join with && and ||.'],
  ['[1, 5, 8][x]', 'Item x from a list, starting over after the last one.'],
  ['s = t >> 12;', 'Gives a value a name. The last line is the equation itself.'],
  ['play("c3 e3 [g3 a3] ~", t >> 11)', 'Notes written as text, one per step of the clock. [ ] shares a step, ~ is a rest.'],
  ['tune("c3 e3", t >> 11)', 'Just the notes, as a sawtooth to use in place of t * 4.'],
  ['beat("x..x o...", t >> 11)', 'A rhythm, as a level for vca(): x is a hit, o a soft one, . a rest.'],
  ['euclid(3, 8, t >> 11)', 'The same for 3 hits spread evenly over 8 steps. Knobs work here.'],
  ['scale("c3 minor", n)', 'Note n of a scale, as a sawtooth.'],
  ['clk', 'Pulses counted at the CLOCK jack: play("c3 e3", clk). Until one arrives it runs from t. RESET starts it over.'],
  ['other', 'The other channel\'s sound, 0 to 255.'],
  ['pent(n)', 'Note n of a pentatonic scale. Play it with t * pent(n) >> 3.'],
  ['tri(x)', 'A smooth triangle wave of x.'],
  ['decay(t, n)', 'Falls from 255 to 0 every 2^n steps: a plucked note.'],
  ['vca(x, level)', 'Sound x at a level from 0 to 255.'],
  ['gain(x, n)  out(sum)', 'A mixer: out(gain(x, 4) + gain(y, 4)). n is in eighths.'],
  ['hash(x)', 'A random-looking number. hash(t) is noise.'],
  ['ones(x)', 'How many bits of x are 1.'],
  ['min(x, y)  max(x, y)', 'The smaller or the larger of two.'],
]) $('help').append(el('dt', { textContent: code }), el('dd', { textContent: text }));

show();
showLibrary();
openLink();
