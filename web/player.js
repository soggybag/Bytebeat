// The preview's sound: t counts up at the PITCH rate and the equation is worked out once per step, as on the module.
import { run, makeRegs } from './compiler.js';

class Player extends AudioWorkletProcessor {
  constructor() {
    super();
    this.s = { a: 0, b: 0, c: 0, rate: 8000, clock: 4 };   // clock: pulses per second, for clk
    this.fine = 0; this.last = 128; this.lastB = 128;      // clk * 256 + how far through the step; the last samples
    this.t = 0; this.frac = 0; this.y = 128; this.blocks = 0;
    this.port.onmessage = ({ data }) => {
      if (data.prog) { this.prog = data.prog; this.regs = makeRegs(data.prog); }
      if (data.progB) { this.progB = data.progB; this.regsB = makeRegs(data.progB); }   // what `other` hears
      if (data.knobsB) this.sB = data.knobsB;
      if (data.restart) { this.t = 0; this.frac = 0; this.fine = 0; }
      Object.assign(this.s, data.knobs);
    };
  }
  process(_, [[out]]) {
    if (!this.prog) return true;
    const { a, b, c, rate, clock } = this.s, step = rate / sampleRate, tick = 256 * clock / sampleRate;
    for (let i = 0; i < out.length; ++i) {
      this.frac += step;
      if (this.frac >= 1) {
        const n = Math.floor(this.frac);
        this.t = (this.t + n) >>> 0; this.frac -= n;
      }
      this.fine = (this.fine + tick) % 4294967296;
      const fine = Math.floor(this.fine), other = this.lastB;
      if (this.progB && this.prog.other) this.lastB = run(this.progB, this.regsB, this.t, this.sB.a, this.sB.b, this.sB.c, fine, this.last);
      this.last = run(this.prog, this.regs, this.t, a, b, c, fine, other);
      out[i] = (this.last - 128) / 128;
    }
    if (++this.blocks % 12 === 0) this.port.postMessage(this.t);
    return true;
  }
}
registerProcessor('bytebeat', Player);
