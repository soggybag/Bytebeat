import { compile, run, makeRegs, makeImage, makeUf2, readUf2, checkSet, LIMITS } from './compiler.js';
import { ORIGINALS, GLITCHSTORM } from './sets.js';

const $ = (id) => document.getElementById(id);
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };
const clone = (x) => JSON.parse(JSON.stringify(x));
const KEY = 'bytebeat-equations';

// ---- state, undo and saving ----
let set, at = 0;
const past = [], future = [];
let lastEdit = '', lastTime = 0;
try { set = checkSet(JSON.parse(localStorage.getItem(KEY))); } catch { set = { ...clone(ORIGINALS), name: 'My equations' }; }

/** Every edit goes through here. Typing in one field within two seconds is one undo step. */
function edit(what, change) {
  const now = Date.now();
  if (what !== lastEdit || now - lastTime > 2000) { past.push(JSON.stringify({ set, at })); if (past.length > 200) past.shift(); }
  lastEdit = what; lastTime = now;
  future.length = 0;
  change(set.eqs[at]);
  save();
}
function save() {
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
function toast(text) {
  $('toast').textContent = text; $('toast').hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { $('toast').hidden = true; }, 5000);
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
const values = () => {
  const e = set.eqs[at];
  const [a, b, c] = [0, 1, 2].map((k) => e.lo[k] + Math.round(knobs[k] * (e.hi[k] - e.lo[k])));
  return { a, b, c, rate: 2 ** (8 + 7 * knobs[3]) };
};

// ---- the picture: 131072 steps of t, top to bottom and then left to right ----
const ctx = $('picture').getContext('2d'), W = 256, H = 128, SPAN = W * 512;
const image = ctx.createImageData(W, H);
let playT = 0, drawnFor = '';
function draw() {
  const base = Math.floor(playT / SPAN) * SPAN, v = values();
  const key = `${at}|${good?.id}|${v.a}|${v.b}|${v.c}|${base}`;
  if (good && key !== drawnFor) {
    drawnFor = key;
    const regs = makeRegs(good.prog);
    for (let x = 0; x < W; ++x)
      for (let y = 0; y < H; ++y) {
        const s = run(good.prog, regs, (base + x * 512 + y * 4) >>> 0, v.a, v.b, v.c) / 255, i = 4 * (y * W + x);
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
const sendProgram = (restart) => node?.port.postMessage({ prog: good?.prog, knobs: values(), restart });

// ---- the selected equation ----
let good, count = 0;   // the last version that compiled: it keeps playing while you type
function tryCompile(src) {
  try { return { prog: compile(src) }; } catch (e) { if (!Number.isFinite(e.at)) throw e; return { error: e }; }
}
function refresh() {
  const v = values();
  [v.a, v.b, v.c].forEach((x, k) => { outputs[k].textContent = x; });
  outputs[3].textContent = `${v.rate < 1000 ? Math.round(v.rate) + ' Hz' : (v.rate / 1000).toFixed(1) + ' kHz'}`;
  node?.port.postMessage({ knobs: v });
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
    $('message').textContent = `Ready. Uses about ${Math.max(1, Math.round(100 * prog.cycles / LIMITS.cycles))}% of what the module can work out per sample.`;
    sendProgram();
  }
  refresh();
  list();
}

function list() {
  $('undo').disabled = !past.length; $('redo').disabled = !future.length;
  [...$('list').children].forEach((li, k) => {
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
  $('nameLabel').textContent = `Name of equation ${at}`;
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

for (const s of [ORIGINALS, GLITCHSTORM])
  $('library').append(el('optgroup', { label: s.name }, ...s.eqs.map((e, k) => el('option', { value: `${s === ORIGINALS ? 'o' : 'g'}${k}`, textContent: e.name }))));
$('library').addEventListener('change', () => {
  const v = $('library').value;
  $('library').value = '';
  if (!v) return;
  lastEdit = '';
  edit('library', () => { set.eqs[at] = clone((v[0] === 'o' ? ORIGINALS : GLITCHSTORM).eqs[+v.slice(1)]); });
  show();
});
$('startFrom').addEventListener('change', () => {
  const s = { o: ORIGINALS, g: GLITCHSTORM }[$('startFrom').value];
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

for (const [code, text] of [
  ['t', 'Time. It counts up by one, and PITCH sets how fast.'],
  ['a  b  c', 'The three knobs, as whole numbers in the ranges above.'],
  ['+ - * / %', 'Arithmetic. % is the remainder: t % 100 counts to 99 and starts over.'],
  ['<< >>', 'Shifts. t >> 8 goes up once every 256 steps of t: use it for rhythm.'],
  ['& | ^ ~', 'And, or, exclusive or, and not, on the bits.'],
  ['x ? y : z', 'y if x is true, otherwise z. Compare with < > <= >= == !=, and join with && and ||.'],
  ['[1, 5, 8][x]', 'Item x from a list, starting over after the last one.'],
  ['s = t >> 12;', 'Gives a value a name. The last line is the equation itself.'],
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
