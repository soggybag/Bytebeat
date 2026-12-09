#include "bytebeat/engine.h"

#include <algorithm>
#include <cmath>

namespace bytebeat {
namespace {

float clamp01(float x) { return std::min(1.f, std::max(0.f, x)); }
uint8_t toByte(float x) { return (uint8_t)std::lround(std::min(1.f, std::max(-1.f, x)) * 127.f + 128.f); }
float fromByte(uint8_t s) { return ((int)s - 128) / 128.f; }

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
    }
    slew_ = 1.f - std::exp(-1.f / (0.06f * fs_));           // ~60 ms: turning TIME warps the pitch like tape
    lpK_ = 1.f - std::exp(-2.f * 3.14159265f * 3500.f / fs_);   // darkens each repeat
    countdown_ = 0;
}

void Engine::resolve(int c, const float knob[K_CHANNEL_COUNT], float cvScale) {
    Channel& ch = ch_[c];
    const int n = kNumEquations;
    int eq = (int)std::floor(knob[K_ALGO] * n * 0.9999f + in.cvAlgo * cvScale * (n / 10.f));
    ch.eq = std::min(n - 1, std::max(0, eq));
    const Equation& e = kEquations[ch.eq];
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

void Engine::updateControls() {
    const float* raw = in.knob;
    if (state.linked) {
        resolve(0, raw, 1.f);
        const float s = clamp01(in.spread + in.cvSpread / 10.f);
        switch (state.spread) {
            case Spread::Offset:
            case Spread::Detune:
                ch_[1].eq = ch_[0].eq;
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
                resolve(1, raw, 1.f);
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
        pickup(raw);
        resolve(0, state.stored[0], 1.f);
        resolve(1, state.stored[1], state.cvTarget == CvTarget::Both ? 1.f : 0.f);
    }
    for (int k = 0; k < K_CHANNEL_COUNT; k++) lastRaw_[k] = raw[k];

    fxAmount_ = clamp01(in.fxAmount + in.cvFx / 10.f);
    fxTime_ = clamp01(in.fxTime + in.cvTime / 10.f);
    if (clockPeriod_ > 0) {
        const int i = std::min(kNumDivisions - 1, (int)(fxTime_ * kNumDivisions));
        delayTarget_ = std::min(kMaxDelaySeconds, clockPeriod_ / fs_ * kDivisions[i]);
    } else {
        delayTarget_ = 0.01f * std::pow(200.f, fxTime_);   // 10 ms .. 2 s
    }
}

float Engine::delayProcess(Delay& d, float x, float target, float amount) {
    const size_t len = d.buf.size();
    d.time += (target - d.time) * slew_;
    const float pos = std::min((float)(len - 2), std::max(1.f, d.time * fs_));
    const size_t i0 = (size_t)pos;
    const float fr = pos - (float)i0;
    const float s0 = fromByte(d.buf[(d.w + len - i0) % len]);
    const float s1 = fromByte(d.buf[(d.w + len - i0 - 1) % len]);
    const float y = s0 + (s1 - s0) * fr;
    const float fb = 0.85f * amount;
    const float mix = 0.5f * std::min(1.f, 2.f * amount);
    d.lp += (y - d.lp) * lpK_;
    d.buf[d.w] = toByte(x + d.lp * fb);   // 8-bit buffer: the repeats get grainier as they recirculate
    d.w = (uint32_t)((d.w + 1) % len);
    return x * (1.f - mix) + y * mix;
}

void Engine::process(float& outA, float& outB) {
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

    if (--countdown_ <= 0) {
        countdown_ = kControlEvery;
        updateControls();
    }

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
    for (auto& c : ch_) c.sample = kEquations[c.eq].fn(c.t, c.a, c.b, c.c);

    uint8_t s[2] = {ch_[0].sample, ch_[1].sample};
    float y[2];
    switch (state.fx) {
        case Fx::Xmod: {   // FX TIME picks the operator, AMOUNT crossfades into it
            const int op = std::min(kXmodOps - 1, (int)(fxTime_ * kXmodOps));
            const uint8_t m[2] = {xmod(op, s[0], s[1]), xmod(op, s[1], s[0])};
            for (int i = 0; i < 2; i++) y[i] = fromByte(s[i]) + (fromByte(m[i]) - fromByte(s[i])) * fxAmount_;
            break;
        }
        case Fx::Crush: {  // FX TIME = sample-and-hold (1..32 samples), AMOUNT = bits (8 .. 1)
            const uint32_t hold = 1 + (uint32_t)(fxTime_ * fxTime_ * 31.f);
            const int bits = 8 - (int)(fxAmount_ * 7.99f);
            const uint8_t mask = (uint8_t)(0xFF << (8 - bits));
            if (crushCount_++ % hold == 0)
                for (int i = 0; i < 2; i++) crushHeld_[i] = s[i] & mask;
            for (int i = 0; i < 2; i++) y[i] = fromByte(crushHeld_[i]);
            break;
        }
        case Fx::Delay:
        default:
            for (int i = 0; i < 2; i++) y[i] = delayProcess(delay_[i], fromByte(s[i]), delayTarget_, fxAmount_);
            break;
    }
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

void Engine::pressFx() { state.fx = (Fx)(((int)state.fx + 1) % (int)Fx::Count); }

Lights Engine::lights() const {
    Lights l;
    l.linked = state.linked;
    l.algo = (uint8_t)ch_[(!state.linked && state.editB) ? 1 : 0].eq;
    l.editA = state.linked || !state.editB;
    l.editB = state.linked || state.editB;
    l.fx = state.fx;
    for (bool p : picked_) l.pickupPending |= !p;
    l.pickupPending &= !state.linked;
    return l;
}

}  // namespace bytebeat
