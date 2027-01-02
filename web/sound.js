// The sound of both pages: one player (player.js), started the way phones want it.
let audio, node, loading, onStop = () => {};

/** Starts the sound and returns the player's node. Call it straight from a tap, with nothing awaited before it: iPhones
 *  only allow sound from one. Throws, with a message for people, if it doesn't start. */
export async function startSound() {
  // An iPhone with its silent switch on mutes web pages, unless they say that they play music.
  try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch { /* not there: nothing to do */ }
  if (!audio) {
    audio = new AudioContext();
    audio.addEventListener('statechange', () => { if (node && audio.state !== 'running') onStop(); });   // a call, another app, a locked phone
  }
  const running = audio.resume();   // before the first await, so that it still counts as the tap
  running.catch(() => {});
  loading ??= audio.audioWorklet.addModule('player.js');
  try { await loading; } catch { loading = undefined; throw new Error("the player didn't load. Check your connection and press Play again."); }
  if (!node) {
    node = new AudioWorkletNode(audio, 'bytebeat', { numberOfInputs: 0, outputChannelCount: [1] });
    // Off with the DC, and not too loud: raw bytebeat is as loud as sound gets.
    node.connect(new BiquadFilterNode(audio, { type: 'highpass', frequency: 12 })).connect(new GainNode(audio, { gain: 0.3 })).connect(audio.destination);
  }
  let timer;
  const late = new Promise((_, no) => { timer = setTimeout(() => no(new Error('the browser is holding it back. Press Play again.')), 3000); });
  try { await Promise.race([running, late]); } finally { clearTimeout(timer); }
  return node;
}
export const stopSound = () => audio?.suspend();
/** fn is called when something other than the page stops the sound (and when the page does). */
export const whenStopped = (fn) => { onStop = fn; };
