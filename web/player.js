// The preview's sound: t counts up at the PITCH rate and the equation is worked out once per step, as on the module.
import { run, makeRegs } from './compiler.js';

class Player extends AudioWorkletProcessor {
  constructor() {
    super();
    this.s = { a: 0, b: 0, c: 0, rate: 8000 };
    this.t = 0; this.frac = 0; this.y = 128; this.blocks = 0;
    this.port.onmessage = ({ data }) => {
      if (data.prog) { this.prog = data.prog; this.regs = makeRegs(data.prog); }
      if (data.restart) { this.t = 0; this.frac = 0; }
      Object.assign(this.s, data.knobs);
    };
  }
  process(_, [[out]]) {
    if (!this.prog) return true;
    const { a, b, c, rate } = this.s, step = rate / sampleRate;
    for (let i = 0; i < out.length; ++i) {
      this.frac += step;
      if (this.frac >= 1) {
        const n = Math.floor(this.frac);
        this.t = (this.t + n) >>> 0; this.frac -= n;
      }
      out[i] = (run(this.prog, this.regs, this.t, a, b, c) - 128) / 128;
    }
    if (++this.blocks % 12 === 0) this.port.postMessage(this.t);
    return true;
  }
}
registerProcessor('bytebeat', Player);
