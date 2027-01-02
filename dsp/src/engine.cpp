#include "bytebeat/engine.h"

#include <algorithm>
#include <cmath>

namespace bytebeat {
namespace {

float clamp01(float x) { return std::min(1.f, std::max(0.f, x)); }
uint8_t toByte(float x) { return (uint8_t)std::lround(std::min(1.f, std::max(-1.f, x)) * 127.f + 128.f); }
float fromByte(uint8_t s) { return ((int)s - 128) / 128.f; }
uint8_t nearestByte(float x) { return (uint8_t)std::min(255L, std::max(0L, std::lround(x * 128.f) + 128L)); }   // undoes fromByte
// Straight up to 0.7, then rounds off towards 1.
float softClip(float x) {
    const float a = std::fabs(x);
    if (a <= 0.7f) return x;
    const float u = (a - 0.7f) / 0.3f;
    return std::copysign(0.7f + 0.3f * u / (1.f + u), x);
}
constexpr float kPi = 3.14159265f;
constexpr float kVcaBelow = 0.02f;   // gate TIME under this: a plain VCA

// Cross-mod operators: logic and arithmetic between the two channels' 8-bit samples.
uint8_t xmod(int op, uint8_t x, uint8_t y) {
    switch (op) {
        case 0: return x ^ y;                                               // XOR
        case 1: return x & y;                                               // AND
        case 2: return x | y;                                               // OR
        case 3: return (uint8_t)((((int)x - 128) * ((int)y - 128)) / 128 + 128);   // ring mod
        default: return (uint8_t)(x - y);                                   // minus (wraps)
    }
}
constexpr int kXmodOps = 5;

// Clocked delay times, as fractions of the clock period (FX TIME picks one when CLOCK is patched).
constexpr float kDivisions[] = {1.f / 8, 1.f / 4, 1.f / 3, 1.f / 2, 2.f / 3, 3.f / 4, 1.f, 3.f / 2, 2.f};
constexpr int kNumDivisions = sizeof(kDivisions) / sizeof(kDivisions[0]);

}  // namespace

void Engine::init(float sampleRate) {
    fs_ = sampleRate;
    for (auto& d : delay_) {
        d.buf.assign((size_t)(kMaxDelaySeconds * fs_) + 2, 128);
        d.w = 0;
        d.time = 0.25f;
        d.lp = 0.f;
        d.filled = 0;
    }
    gateAttack_ = 1.f - std::exp(-1.f / (0.001f * fs_));    // 1 ms
    dcK_ = 1.f - std::exp(-2.f * kPi * 8.f / fs_);
    slew_ = 1.f - std::exp(-1.f / (0.06f * fs_));           // ~60 ms: turning TIME warps the pitch like tape
    lpK_ = 1.f - std::exp(-2.f * 3.14159265f * 3500.f / fs_);   // darkens each repeat
    slot_ = 0;
    primed_ = false;
    fxOn_ = -1;
    clkSeen_ = clkWait_ = clkLong_ = false;
    clkCount_ = clkSince_ = clkFine_ = 0;
}

void Engine::resolve(int c, const float knob[K_CHANNEL_COUNT], float cvScale) {
    Channel& ch = ch_[c];
    const int n = kNumEquations;
    int eq = (int)std::floor(knob[K_ALGO] * n * 0.9999f + in.cvAlgo * cvScale * (n / 10.f));
    ch.eq = std::min(n - 1, std::max(0, eq));
    Equation e = (state.set == Set::Originals ? kOriginals : kEquations)[ch.eq];
    const Program* p = customFor(ch.eq);
    if (p) e = {nullptr, p->lo[0], p->hi[0], p->lo[1], p->hi[1], p->lo[2], p->hi[2]};
    if (p != runner_[c].p) runner_[c].use(p);
    auto map = [](float v, uint8_t lo, uint8_t hi) { return (uint32_t)(lo + std::lround(v * (hi - lo))); };
    ch.a = map(clamp01(knob[K_A] + in.cvA * cvScale / 10.f), e.aMin, e.aMax);
    ch.b = map(clamp01(knob[K_B] + in.cvB * cvScale / 10.f), e.bMin, e.bMax);
    ch.c = map(clamp01(knob[K_C] + in.cvC * cvScale / 10.f), e.cMin, e.cMax);
    // PITCH: 256 Hz .. 32.8 kHz over the knob (GlitchStorm's RATE was 256 .. 32000, linear), 1 V/oct on top.
    const float oct = 8.f + 7.f * knob[K_PITCH] + in.cvPitch * cvScale;
    ch.rate = std::min(4.f * fs_, std::max(1.f, std::exp2(oct)));
}

void Engine::pickup(const float raw[K_CHANNEL_COUNT]) {
    float* stored = state.stored[state.editB ? 1 : 0];
    for (int k = 0; k < K_CHANNEL_COUNT; k++) {
        if (!picked_[k]) {
            const bool near = std::fabs(raw[k] - stored[k]) < 0.02f;
            const bool crossed = (lastRaw_[k] - stored[k]) * (raw[k] - stored[k]) <= 0.f;
            picked_[k] = near || crossed;
        }
        if (picked_[k]) stored[k] = raw[k];
    }
}

// The control work, spread over the 32 samples: exp2, pow and tan for everything at once took longer than one sample
// lasts on the module. Slot 0 is left free, because the firmware copies its inputs there.
void Engine::controlStep(int slot) {
    switch (slot) {
        case 2: updateA(), updateSync(ch_[0]); break;
        case 7: updateB(), updateSync(ch_[1]); break;
        case 12: fxButton(in.fxButton), updateFx(); break;
        case 17: updateDelay(); break;
        case 22: updateFilter(); break;
        case 27: updateGate(); break;
        default: break;
    }
}

// How PITCH compares with the clock's own speed, 2048 of t per pulse.
void Engine::updateSync(Channel& c) {
    if (!synced()) return;
    const float ratio = c.rate * (float)clkPeriod_ / (2048.f * fs_);
    c.ratio = (uint32_t)std::max(1.f, ratio * 256.f + 0.5f);
    const float oct = std::log2(ratio);
    // Past the halfway point before it moves, so a knob or CV resting there doesn't flicker.
    if (std::fabs(oct - (float)c.octave) > 0.6f) c.octave = std::min(8, std::max(-8, (int)std::lround(oct)));
}

// One sample of a channel's equation.
uint8_t Engine::play(int i, const Equation& e) {
    Channel& c = ch_[i];
    Runner& custom = runner_[i];
    uint32_t t = c.t;
    if (synced() && !(custom.p && custom.usesClk)) {
        // Late pulses (and a reset, until the next one) hold the end of the step.
        constexpr float kEnd = 0.9999f;
        const float through = clkWait_ ? kEnd : std::min(kEnd, (float)clkSince_ / (float)clkPeriod_);
        const int bits = 11 + (state.sync == ClockSync::Octaves ? c.octave : 0);
        const bool offset = i == 1 && state.linked && state.spread == Spread::Offset;
        t = (clkCount_ << bits) + (uint32_t)(through * (float)(1u << bits));
        if (state.sync == ClockSync::Split) {
            if (!custom.p && e.split) {
                c.play = t + (offset ? offset_ : 0u);
                return e.split(c.t, c.play, c.ratio, c.a, c.b, c.c);
            }
            // One counter for everything: the clock's above bit 11, and below it PITCH's, which starts again each pulse.
            const Channel& from = offset ? ch_[0] : c;
            t = (clkCount_ << 11) | ((from.t - from.pulseT) & 2047);
        }
        if (offset) t += offset_;
    }
    c.play = t;
    return custom.p ? custom.run(t, c.a, c.b, c.c) : e.fn(t, c.a, c.b, c.c);
}

void Engine::updateA() {
    if (!state.linked) pickup(in.knob);
    resolve(0, state.linked ? in.knob : state.stored[0], 1.f);
    for (int k = 0; k < K_CHANNEL_COUNT; k++) lastRaw_[k] = in.knob[k];
}

void Engine::updateB() {
    const float* raw = in.knob;
    if (state.linked) {
        const float s = clamp01(in.spread + in.cvSpread / 10.f);
        switch (state.spread) {
            case Spread::Offset:
            case Spread::Detune:
                ch_[1].eq = ch_[0].eq;
                if (runner_[1].p != runner_[0].p) runner_[1].use(runner_[0].p);
                ch_[1].a = ch_[0].a, ch_[1].b = ch_[0].b, ch_[1].c = ch_[0].c;
                // Detune: B runs up to a semitone fast, so the patterns drift apart and meet again.
                ch_[1].rate = ch_[0].rate * (state.spread == Spread::Detune ? std::exp2(s / 12.f) : 1.f);
                offset_ = (uint32_t)(s * s * 65536.f);   // Offset: squared, so the start of the knob is fine-grained
                break;
            case Spread::Vars: {
                float k[K_CHANNEL_COUNT];
                for (int i = 0; i < K_CHANNEL_COUNT; i++) k[i] = raw[i];
                for (int i = K_A; i <= K_C; i++) k[i] = std::fmod(raw[i] + 0.5f * s, 1.0001f);
                resolve(1, k, 1.f);
                break;
            }
            case Spread::Neighbour: {
                const int eq = (ch_[0].eq + (int)std::lround(s * (kNumEquations - 1))) % kNumEquations;
                float k[K_CHANNEL_COUNT];
                for (int i = 0; i < K_CHANNEL_COUNT; i++) k[i] = raw[i];
                k[K_ALGO] = (eq + 0.5f) / kNumEquations;
                const float saved = in.cvAlgo;   // the neighbour is relative to A's equation, CV included
                in.cvAlgo = 0.f;
                resolve(1, k, 1.f);
                in.cvAlgo = saved;
                break;
            }
            default: break;
        }
    } else {
        resolve(1, state.stored[1], state.cvTarget == CvTarget::Both ? 1.f : 0.f);
    }
}

// Tap (acts on release) = next effect, hold = keep on / release.
void Engine::fxButton(bool down) {
    const float dt = kControlEvery / fs_;
    fxClock_ += dt;
    if (fxClock_ > 1000.f) fxClock_ -= 990.f;   // whole seconds: the wink keeps its beat
    if (down) {
        if (!fxWasDown_) fxDownTime_ = 0.f, fxHoldFired_ = false;
        fxDownTime_ += dt;
        if (!fxHoldFired_ && fxDownTime_ >= kFxHoldSeconds) {
            fxHoldFired_ = true;
            holdFx();
        }
    } else if (fxWasDown_ && !fxHoldFired_) {
        pressFx();
    }
    fxWasDown_ = down;
}

// TIME and AMOUNT for every effect: the selected one follows the knobs and CVs, the kept ones use their stored
// values.
void Engine::updateFx() {
    const float raw[2] = {in.fxTime, in.fxAmount};
    float* sel = state.fxStored[(int)state.fx];
    for (int k = 0; k < 2; k++) {
        if (!fxPicked_[k])
            fxPicked_[k] = std::fabs(raw[k] - sel[k]) < 0.02f || (lastFxRaw_[k] - sel[k]) * (raw[k] - sel[k]) <= 0.f;
        if (fxPicked_[k] && state.fx != Fx::Off) sel[k] = raw[k];
        lastFxRaw_[k] = raw[k];
    }
    for (int f = 1; f < kNumFx; f++) {
        const bool cv = f == (int)state.fx;
        // The gate's level CV is scaled for envelopes: 5 V opens it fully.
        const float amountPerVolt = f == (int)Fx::Gate ? 0.2f : 0.1f;
        fxTime_[f] = clamp01(state.fxStored[f][0] + (cv ? in.cvTime * 0.1f : 0.f));
        fxAmount_[f] = clamp01(state.fxStored[f][1] + (cv ? in.cvFx * amountPerVolt : 0.f));
    }
    // An effect that has just come on (or gone off) can't wait for its slot: it would start on old settings, or
    // on what the delay held last time.
    int on = 0;
    for (int f = 1; f < kNumFx; f++) on |= fxActive((Fx)f) << f;
    if (on != fxOn_) {
        fxOn_ = on;
        updateDelay(), updateFilter(), updateGate();
    }
}

void Engine::updateDelay() {
    const float delayTime = fxTime_[(int)Fx::Delay];
    if (clockPeriod_ > 0) {
        const int i = std::min(kNumDivisions - 1, (int)(delayTime * kNumDivisions));
        delayTarget_ = std::min(kMaxDelaySeconds, clockPeriod_ / fs_ * kDivisions[i]);
    } else {
        delayTarget_ = 0.01f * std::pow(200.f, delayTime);   // 10 ms .. 2 s
    }
    const bool delayOn = fxActive(Fx::Delay);
    if (delayOn && !delayWasOn_)
        for (auto& d : delay_) d.filled = 0, d.lp = 0.f;
    delayWasOn_ = delayOn;
}

void Engine::updateFilter() {
    if (fxActive(Fx::Filter)) {   // TIME = cutoff, 30 Hz .. 16 kHz; AMOUNT = resonance
        const float amt = fxAmount_[(int)Fx::Filter];
        cutoff_ += (fxTime_[(int)Fx::Filter] - cutoff_) * std::min(1.f, kControlEvery / (0.004f * fs_));   // ~4 ms
        const float fc = std::min(0.45f * fs_, 30.f * std::exp2(cutoff_ * 9.06f));
        fltG_ = std::tan(kPi * fc / fs_);
        fltK_ = 1.4f - 1.32f * amt;             // Q 0.7 .. 12
        fltA_ = 1.f / (1.f + fltG_ * (fltG_ + fltK_));
    }
}

void Engine::updateGate() {
    if (fxActive(Fx::Gate)) {     // TIME = decay, 20 ms .. 4 s (fully down: a plain VCA); AMOUNT = how far open
        const float time = fxTime_[(int)Fx::Gate];
        gateVca_ = time < kVcaBelow;
        gateDecay_ = 1.f - std::exp(-1.f / (0.02f * std::pow(200.f, time) * 0.33f * fs_));
        // The filter closes with the level: 40 Hz .. 16 kHz.
        gateK_ = 1.f - std::exp(-2.f * kPi * std::min(0.45f * fs_, 40.f * std::exp2(gateEnv_ * 8.64f)) / fs_);
    } else {
        gateEnv_ = 0.f, gateStruck_ = false;
    }
}

// A trigger or gate at the AMOUNT jack plucks the low pass gate: from under 1 V to over 2.5 V within 3 ms. It is caught
// here, every sample, so even a 1 ms trigger opens the gate all the way. A slower envelope just opens it as far as it
// goes. As with every effect's CV, only while the gate is the selected effect.
void Engine::gateTrigger() {
    if (in.cvFx < 1.f) {
        gateArmed_ = true, gateRise_ = 0;
    } else if (gateArmed_) {
        const bool fast = ++gateRise_ <= (uint32_t)(0.003f * fs_);
        if (!fast || in.cvFx > 2.5f) gateArmed_ = false;
        if (fast && in.cvFx > 2.5f && state.fx == Fx::Gate) gateStruck_ = true;
    }
}

float Engine::delayProcess(Delay& d, float x, float target, float amount) {
    const size_t len = d.buf.size();
    d.time += (target - d.time) * slew_;
    const float pos = std::min((float)(len - 2), std::max(1.f, d.time * fs_));
    const size_t i0 = (size_t)pos;
    const float fr = pos - (float)i0;
    const float s0 = i0 <= d.filled ? fromByte(d.buf[(d.w + len - i0) % len]) : 0.f;
    const float s1 = i0 + 1 <= d.filled ? fromByte(d.buf[(d.w + len - i0 - 1) % len]) : 0.f;
    const float y = s0 + (s1 - s0) * fr;
    const float fb = 0.85f * amount;
    const float mix = 0.5f * std::min(1.f, 2.f * amount);
    d.lp += (y - d.lp) * lpK_;
    d.buf[d.w] = toByte(x + d.lp * fb);   // 8-bit buffer: the repeats get grainier as they recirculate
    d.w = (uint32_t)((d.w + 1) % len);
    if (d.filled < len) ++d.filled;
    return x * (1.f - mix) + y * mix;
}

// RESET and CLOCK usually arrive together, but not on the same sample. A reset within 5 ms of a pulse makes that pulse
// step 0; otherwise the equation waits, silent, and the next pulse is step 0.
void Engine::countClock(bool resetEdge, bool clockEdge) {
    constexpr uint32_t kMost = 1u << 23;   // samples: * 256 still fits
    if (clkSince_ < kMost) ++clkSince_;
    if (resetEdge && clkSeen_) {
        clkCount_ = 0;
        clkWait_ = clkSince_ > (uint32_t)(0.005f * fs_);
    }
    if (clockEdge) {
        if (!clkSeen_) {
            clkSeen_ = true;
            clkPeriod_ = std::max<uint32_t>(1, (uint32_t)(0.25f * fs_));   // a guess, until the second pulse
        } else {
            // One long gap is a stopped sequencer, not a new tempo; two in a row are a slow one.
            const bool gap = clkSince_ / 4 > clkPeriod_;
            if (!gap || clkLong_) clkPeriod_ = std::max<uint32_t>(1, clkSince_);
            clkLong_ = gap && !clkLong_;
            if (!clkWait_) ++clkCount_;
        }
        clkWait_ = false;
        clkSince_ = 0;
    }
    clkFine_ = clkCount_ * 256 + (clkWait_ ? 255 : std::min<uint32_t>(255, clkSince_ * 256 / clkPeriod_));
}

void Engine::process(float& outA, float& outB) {
    const bool pulse = (in.reset && !lastReset_) || (in.clock && !lastClock_);
    countClock(in.reset && !lastReset_, in.clock && !lastClock_);
    if (in.reset && !lastReset_) {
        for (auto& c : ch_) c.t = 0, c.frac = 0.f;
    }
    lastReset_ = in.reset;
    if (in.clock && !lastClock_) {
        clockPeriod_ = samplesSinceClock_ < (uint32_t)(4.f * fs_) ? samplesSinceClock_ : 0;
        samplesSinceClock_ = 0;
    }
    lastClock_ = in.clock;
    if (++samplesSinceClock_ > (uint32_t)(4.f * fs_)) clockPeriod_ = 0, samplesSinceClock_ = (uint32_t)(4.f * fs_);

    if (primed_) {
        controlStep(slot_);
    } else {
        for (int s = 0; s < kControlEvery; s++) controlStep(s);
        primed_ = true;
    }
    if (++slot_ >= kControlEvery) slot_ = 0;

    auto advance = [this](Channel& c) {
        c.frac += c.rate / fs_;
        const uint32_t n = (uint32_t)c.frac;
        c.t += n;
        c.frac -= (float)n;
    };
    advance(ch_[0]);
    const bool shareClock = state.linked && state.spread != Spread::Detune;
    if (shareClock) {
        ch_[1].t = ch_[0].t + (state.spread == Spread::Offset ? offset_ : 0u);
        ch_[1].frac = ch_[0].frac;
    } else {
        advance(ch_[1]);
    }
    if (pulse)
        for (auto& c : ch_) c.pulseT = c.t;
    const Equation* set = state.set == Set::Originals ? kOriginals : kEquations;
    const uint32_t before[2] = {ch_[0].sample, ch_[1].sample};
    for (int i = 0; i < 2; i++) {
        Channel& c = ch_[i];
        runner_[i].in[0] = clkSeen_ ? clkFine_ : c.t >> 3;   // no clock yet: a step every 2048 of t
        runner_[i].in[1] = before[1 - i];
        c.sample = play(i, set[c.eq]);
    }

    // The chain, always in this order: cross-mod, bitcrush, filter, gate, delay (last, so echoes ring on after
    // the gate closes).
    const uint8_t s[2] = {ch_[0].sample, ch_[1].sample};
    float y[2] = {fromByte(s[0]), fromByte(s[1])};
    if (fxActive(Fx::Xmod)) {    // TIME picks the operator, AMOUNT crossfades into it
        const int op = std::min(kXmodOps - 1, (int)(fxTime_[(int)Fx::Xmod] * kXmodOps));
        const float amt = fxAmount_[(int)Fx::Xmod];
        for (int i = 0; i < 2; i++) y[i] += (fromByte(xmod(op, s[i], s[1 - i])) - y[i]) * amt;
    }
    if (fxActive(Fx::Crush)) {   // TIME = sample-and-hold (1..32 samples), AMOUNT = bits (8 .. 1)
        const float time = fxTime_[(int)Fx::Crush];
        const uint32_t hold = 1 + (uint32_t)(time * time * 31.f);
        const int bits = 8 - (int)(fxAmount_[(int)Fx::Crush] * 7.99f);
        const uint8_t mask = (uint8_t)(0xFF << (8 - bits));
        if (crushCount_++ % hold == 0)
            for (int i = 0; i < 2; i++) crushHeld_[i] = fromByte(nearestByte(y[i]) & mask);
        for (int i = 0; i < 2; i++) y[i] = crushHeld_[i];
    }
    if (fxActive(Fx::Filter)) {
        const float drive = 1.f - 0.4f * fxAmount_[(int)Fx::Filter];   // room for the resonant peak
        for (int i = 0; i < 2; i++) {
            const float v3 = y[i] * drive - svf2_[i];
            const float v1 = fltA_ * (svf1_[i] + fltG_ * v3);
            const float v2 = svf2_[i] + fltG_ * v1;
            svf1_[i] = 2.f * v1 - svf1_[i];
            svf2_[i] = 2.f * v2 - svf2_[i];
            y[i] = softClip(v2);
        }
    }
    gateTrigger();
    if (fxActive(Fx::Gate)) {
        const float open = fxAmount_[(int)Fx::Gate];
        if (gateVca_) gateStruck_ = false;
        const float target = gateStruck_ ? 1.f : open;
        gateEnv_ += (target - gateEnv_) * (gateVca_ || target > gateEnv_ ? gateAttack_ : gateDecay_);
        if (gateStruck_ && gateEnv_ > 0.95f) gateStruck_ = false;
        for (int i = 0; i < 2; i++) {
            gateDc_[i] += (y[i] - gateDc_[i]) * dcK_;   // bytebeat carries DC: gating it would thump
            float x = y[i] - gateDc_[i];
            if (!gateVca_) {
                gateLp1_[i] += (x - gateLp1_[i]) * gateK_;
                gateLp2_[i] += (gateLp1_[i] - gateLp2_[i]) * gateK_;
                x = gateLp2_[i];
            }
            y[i] = std::min(1.f, std::max(-1.f, x * gateEnv_));
        }
    }
    if (fxActive(Fx::Delay))
        for (int i = 0; i < 2; i++) y[i] = delayProcess(delay_[i], y[i], delayTarget_, fxAmount_[(int)Fx::Delay]);
    outA = y[0];
    outB = y[1];
}

void Engine::pressLink() {
    state.linked = !state.linked;
    if (!state.linked) {   // going free: both channels start from the current knobs, editing A
        for (int c = 0; c < 2; c++)
            for (int k = 0; k < K_CHANNEL_COUNT; k++) state.stored[c][k] = in.knob[k];
        state.editB = false;
        for (bool& p : picked_) p = true;
    }
}

void Engine::pressEdit() {
    if (state.linked) return;
    state.editB = !state.editB;
    for (int k = 0; k < K_CHANNEL_COUNT; k++) picked_[k] = false, lastRaw_[k] = in.knob[k];
}

void Engine::pressFx() {
    state.fx = (Fx)(((int)state.fx + 1) % kNumFx);
    // An effect that was kept on waits for the knobs to pass its settings; any other follows them at once.
    const bool kept = (state.fxHeld >> (int)state.fx) & 1;
    fxPicked_[0] = fxPicked_[1] = !kept;
    lastFxRaw_[0] = in.fxTime, lastFxRaw_[1] = in.fxAmount;
    fxClock_ = 0.2f;   // past the wink, so the new number shows straight away
    fxCleared_ = false;
}

void Engine::holdFx() {
    fxCleared_ = state.fx == Fx::Off;
    if (fxCleared_) state.fxHeld = 0;
    else state.fxHeld ^= (uint8_t)(1u << (int)state.fx);
    fxClock_ = 0.f;    // both ways the lights go out for a moment: heard you
}

Lights Engine::lights() const {
    Lights l;
    l.linked = state.linked;
    l.algo = (uint8_t)ch_[(!state.linked && state.editB) ? 1 : 0].eq;
    l.editA = state.linked || !state.editB;
    l.editB = state.linked || state.editB;
    const bool kept = (state.fxHeld >> (int)state.fx) & 1;
    const float phase = std::fmod(fxClock_, 1.f);
    static constexpr uint8_t kFxLights[kNumFx] = {0, 1, 2, 3, 4, 6};   // the gate is DLY + XOR: neighbours, as printed
    l.fxBits = kFxLights[(int)state.fx];
    if (state.fx == Fx::Off) {
        if (fxCleared_ && fxClock_ < 0.3f) l.fxBits = 7;
    } else if (kept && !(fxPicked_[0] && fxPicked_[1])) {
        if (std::fmod(fxClock_, 0.25f) > 0.125f) l.fxBits = 0;
    } else if (kept ? phase < 0.12f : fxClock_ < 0.12f) {
        l.fxBits = 0;
    }
    for (bool p : picked_) l.pickupPending |= !p;
    l.pickupPending &= !state.linked;
    return l;
}

}  // namespace bytebeat
