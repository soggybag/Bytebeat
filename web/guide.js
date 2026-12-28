// The guide page's examples: a Play button for each, and a slider for each knob it uses. The equation comes from the
// example's own link to the editor (web/share.js).
import { compile } from './compiler.js';
import { fromHash } from './share.js';
import { DRONE } from './sets.js';

const RATE = 8192;   // steps of t per second, as the guide says and the editor starts with
const drone = { progB: compile(DRONE), knobsB: { a: 0, b: 0, c: 0 } };
const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
let audio, node, starting = false, current = null;

function toast(text) {
  const t = document.getElementById('toast');
  t.textContent = text; t.hidden = false;
  setTimeout(() => { t.hidden = true; }, 5000);
}
async function sound() {
  audio ??= new AudioContext();
  if (!node) {
    await audio.audioWorklet.addModule('player.js');
    node = new AudioWorkletNode(audio, 'bytebeat', { numberOfInputs: 0, outputChannelCount: [1] });
    // As the editor: off with the DC, and not too loud.
    node.connect(new BiquadFilterNode(audio, { type: 'highpass', frequency: 12 })).connect(new GainNode(audio, { gain: 0.3 })).connect(audio.destination);
  }
  await audio.resume();
}
function stop() {
  if (!current) return;
  current.button.textContent = 'Play';
  current = null;
  audio.suspend();
}

for (const box of document.querySelectorAll('.example')) {
  const controls = box.querySelector('.controls'), link = controls.querySelector('a');
  const eq = await fromHash(link.hash);
  const prog = compile(eq.src), knobs = { rate: RATE, clock: 4 };
  const button = el('button', { textContent: 'Play' });
  button.setAttribute('aria-label', `Play ${box.dataset.name}`);
  const example = { button };
  const sliders = ['a', 'b', 'c'].flatMap((name, k) => {
    knobs[name] = eq.lo[k] + Math.round((eq.hi[k] - eq.lo[k]) / 2);
    if (!new RegExp(`\\b${name}\\b`).test(eq.src)) return [];
    const out = el('output', { textContent: knobs[name] });
    const input = el('input', { type: 'range', min: eq.lo[k], max: eq.hi[k], step: 1, value: knobs[name] });
    input.addEventListener('input', () => {
      knobs[name] = +input.value;
      out.textContent = input.value;
      if (current === example) node.port.postMessage({ knobs });
    });
    const label = el('label', { className: 'slider' });
    label.append(name.toUpperCase(), input, out);
    return [label];
  });
  if (prog.clk) {   // the pulses a sequencer would send
    const out = el('output', { textContent: '4 a second' });
    const input = el('input', { type: 'range', min: 0.5, max: 16, step: 0.5, value: 4 });
    input.addEventListener('input', () => {
      knobs.clock = +input.value;
      out.textContent = `${input.value} a second`;
      if (current === example) node.port.postMessage({ knobs });
    });
    const label = el('label', { className: 'slider' });
    label.append('CLOCK', input, out);
    sliders.push(label);
  }
  button.addEventListener('click', async () => {
    if (starting) return;
    if (current === example) { stop(); return; }
    starting = true;
    try {
      stop();
      await sound();
      node.port.postMessage({ prog, knobs, ...drone, restart: true });
      current = example;
      button.textContent = 'Stop';
    } catch (e) {
      toast(`The sound didn't start: ${e.message}`);
    } finally { starting = false; }
  });
  controls.prepend(button, ...sliders);
}
