// Desktop tests for the shared core: `make test`.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../firmware/src/steady.h"
#include "bytebeat/engine.h"
#include "bytebeat/equations.h"

using namespace bytebeat;

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures++;                                                      \
        }                                                                    \
    } while (0)

// Every equation at the corners and middle of its a/b/c ranges, over 2^20 values of t and a few near the wrap.
// The point is that nothing traps (x % 0, x / 0) under -fsanitize=undefined (`make test-ubsan`).
static void testEquationsSafe() {
    unsigned long sum = 0;
    for (int e = 0; e < 2 * kNumEquations; e++) {
        const Equation& q = e < kNumEquations ? kEquations[e] : kOriginals[e - kNumEquations];
        const uint32_t av[] = {q.aMin, (uint32_t)(q.aMin + q.aMax) / 2, q.aMax};
        const uint32_t bv[] = {q.bMin, (uint32_t)(q.bMin + q.bMax) / 2, q.bMax};
        const uint32_t cv[] = {q.cMin, (uint32_t)(q.cMin + q.cMax) / 2, q.cMax};
        for (uint32_t a : av)
            for (uint32_t b : bv)
                for (uint32_t c : cv) {
                    for (uint32_t t = 0; t < (1u << 20); t += 7) sum += q.fn(t, a, b, c);
                    for (uint32_t t = 0xFFFFFF00u; t != 0; t++) sum += q.fn(t, a, b, c);
                }
    }
    CHECK(sum > 0);
}

// Each equation should actually move (not a constant) somewhere in the middle of its ranges.
static void testEquationsMove() {
    for (int e = 0; e < kNumEquations; e++) {
        const Equation& q = kEquations[e];
        const uint32_t a = (q.aMin + q.aMax) / 2, b = (q.bMin + q.bMax) / 2, c = (q.cMin + q.cMax) / 2;
        uint8_t lo = 255, hi = 0;
        for (uint32_t t = 0; t < 200000; t++) {
            const uint8_t s = q.fn(t, a, b, c);
            lo = s < lo ? s : lo, hi = s > hi ? s : hi;
        }
        if (hi - lo < 16) std::printf("note: equation %d spans only %d..%d at mid settings\n", e, lo, hi);
    }
}

static void run(Engine& e, int n, float* lastA = nullptr, float* lastB = nullptr);

// Our own set promises more: at 8 kHz every setting sounds, and each knob changes something.
static void testOriginals() {
    auto energy = [](const Equation& q, uint32_t a, uint32_t b, uint32_t c) {
        double sum = 0, sq = 0;
        for (uint32_t t = 0; t < 65536; t++) {
            const double x = q.fn(t, a, b, c);
            sum += x, sq += x * x;
        }
        return sq / 65536 - (sum / 65536) * (sum / 65536);
    };
    for (int e = 0; e < kNumEquations; e++) {
        const Equation& q = kOriginals[e];
        for (uint32_t a = q.aMin; a <= q.aMax; a += 3)
            for (uint32_t b = q.bMin; b <= q.bMax; b += 1 + (q.bMax - q.bMin) / 8u)
                for (uint32_t c = q.cMin; c <= q.cMax; c += 3)
                    if (energy(q, a, b, c) < 16.0) {
                        std::printf("original %d nearly silent at %u %u %u\n", e, a, b, c);
                        failures++;
                    }
        const uint32_t m[3] = {(q.aMin + q.aMax) / 2u, (q.bMin + q.bMax) / 2u, (q.cMin + q.cMax) / 2u};
        int diff[3] = {};
        for (uint32_t t = 0; t < 65536; t++) {
            const uint8_t s = q.fn(t, m[0], m[1], m[2]);
            diff[0] += s != q.fn(t, m[0] + 1, m[1], m[2]);
            diff[1] += s != q.fn(t, m[0], m[1] + 1, m[2]);
            diff[2] += s != q.fn(t, m[0], m[1], m[2] + 1);
        }
        for (int d : diff) CHECK(d > 1000);
    }
    Engine e;
    e.init(48000);
    e.state.set = Set::Originals;
    run(e, 4800);
}

static void run(Engine& e, int n, float* lastA, float* lastB) {
    float a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        e.process(a, b);
        if (!(std::isfinite(a) && std::isfinite(b) && std::fabs(a) <= 1.01f && std::fabs(b) <= 1.01f)) {
            CHECK(!"output out of range");
            return;
        }
    }
    if (lastA) *lastA = a;
    if (lastB) *lastB = b;
}

static void testLinkedOffset() {
    Engine e;
    e.init(48000);
    e.in.knob[K_PITCH] = 4.f / 7.f;   // 2^12 = 4096 Hz
    e.in.spread = 0.f;
    run(e, 4800);
    CHECK(std::fabs(e.rate(0) - 4096.f) < 1.f);
    CHECK(e.t(0) == e.t(1));          // SPREAD 0: identical channels
    e.in.spread = 0.5f;
    run(e, 64);
    CHECK(e.t(1) - e.t(0) == 16384);  // 0.5^2 * 65536
}

static void testDetuneDrifts() {
    Engine e;
    e.init(48000);
    e.state.spread = Spread::Detune;
    e.in.spread = 1.f;
    run(e, 48000);
    const double ratio = (double)e.t(1) / (double)e.t(0);
    CHECK(std::fabs(ratio - std::exp2(1.0 / 12.0)) < 0.01);
}

static void testNeighbour() {
    Engine e;
    e.init(48000);
    e.state.spread = Spread::Neighbour;
    e.in.knob[K_ALGO] = 3.5f / kNumEquations;
    e.in.spread = 2.f / (kNumEquations - 1);
    run(e, 64);
    CHECK(e.algo(0) == 3);
    CHECK(e.algo(1) == 5);
}

static void testFreeModePickup() {
    Engine e;
    e.init(48000);
    e.in.knob[K_PITCH] = 0.2f;
    run(e, 64);
    e.pressLink();                    // free, editing A; both start at the knobs
    CHECK(!e.state.linked && !e.state.editB);
    e.in.knob[K_PITCH] = 0.8f;        // A follows the knob
    run(e, 64);
    CHECK(std::fabs(e.state.stored[0][K_PITCH] - 0.8f) < 1e-6f);
    CHECK(std::fabs(e.state.stored[1][K_PITCH] - 0.2f) < 1e-6f);
    e.pressEdit();                    // now editing B: the knob (0.8) must not jump B (0.2)
    e.in.knob[K_PITCH] = 0.7f;
    run(e, 64);
    CHECK(std::fabs(e.state.stored[1][K_PITCH] - 0.2f) < 1e-6f);
    CHECK(e.lights().pickupPending);
    e.in.knob[K_PITCH] = 0.19f;       // passes B's value: picked up
    run(e, 64);
    e.in.knob[K_PITCH] = 0.3f;
    run(e, 64);
    CHECK(std::fabs(e.state.stored[1][K_PITCH] - 0.3f) < 1e-6f);
    CHECK(std::fabs(e.state.stored[0][K_PITCH] - 0.8f) < 1e-6f);
    CHECK(e.rate(0) > e.rate(1));
}

static void testReset() {
    Engine e;
    e.init(48000);
    run(e, 10000);
    CHECK(e.t(0) > 0);
    e.in.reset = true;
    run(e, 1);
    CHECK(e.t(0) < 2);
}

// Free-running delay: FX TIME 0 = 10 ms, 1 = 2 s; the wet signal differs from the dry one.
static void testDelayTime() {
    Engine wet, dry;
    wet.init(48000), dry.init(48000);
    wet.in.fxTime = dry.in.fxTime = 0.f;
    wet.in.fxAmount = 1.f;
    double diff = 0;
    for (int i = 0; i < 48000; i++) {
        float a, b, c, d;
        wet.process(a, b), dry.process(c, d);
        diff += (double)std::fabs(a - c);
    }
    CHECK(std::fabs(wet.delayTime(0) - 0.01f) < 0.001f);
    CHECK(diff > 100.0);
    wet.in.fxTime = 1.f;
    run(wet, 96000);
    CHECK(std::fabs(wet.delayTime(0) - 2.f) < 0.01f);
}

// With CLOCK patched, FX TIME picks a division of the clock period.
static void testClockedDelay() {
    Engine e;
    e.init(48000);
    e.in.fxTime = 0.5f;               // index 4 of 9: 2/3 of the period
    for (int beat = 0; beat < 8; beat++) {
        e.in.clock = true;
        run(e, 10);
        e.in.clock = false;
        run(e, 12000 - 10);           // 0.25 s period
    }
    CHECK(std::fabs(e.delayTime(0) - 0.25f * 2.f / 3.f) < 0.005f);
}

static void testFxAll() {
    for (int f = 0; f < (int)Fx::Count; f++)
        for (float t : {0.f, 0.5f, 1.f})
            for (float amt : {0.f, 0.5f, 1.f}) {
                Engine e;
                e.init(44100);
                e.state.fx = (Fx)f;
                e.in.fxTime = t, e.in.fxAmount = amt;
                run(e, 4410);
            }
}

static float rmsA(Engine& e, int n) {
    double sum = 0;
    float a, b;
    for (int i = 0; i < n; i++) e.process(a, b), sum += (double)a * (double)a;
    return (float)std::sqrt(sum / n);
}

static void button(Engine& e, float seconds) {
    e.in.fxButton = true;
    run(e, (int)(seconds * 48000.f));
    e.in.fxButton = false;
    run(e, 64);
}

// Tap = next, hold = keep on. DLY / XOR / BIT = 4 / 2 / 1: every effect has its own lights, two of them neighbours.
static void testFxButton() {
    Engine e;
    e.init(48000);
    e.state.fx = Fx::Off;
    run(e, 9600);
    CHECK(e.lights().fxBits == 0);
    const int lit[kNumFx] = {0, 1, 2, 3, 4, 6};
    for (int f = 1; f < kNumFx; f++) {
        button(e, 0.1f);
        CHECK(e.state.fx == (Fx)f && e.lights().fxBits == lit[f] && e.state.fxHeld == 0);
    }
    button(e, 0.1f);
    CHECK(e.state.fx == Fx::Off);
    button(e, 0.1f);
    button(e, 1.f);                   // keep BIT on; the release is not a tap
    CHECK(e.state.fx == Fx::Crush && e.state.fxHeld == 2);
    button(e, 0.1f);
    CHECK(e.state.fx == Fx::Xmod && e.fxActive(Fx::Crush) && e.fxActive(Fx::Xmod));
    button(e, 0.1f);
    CHECK(e.fxActive(Fx::Crush) && !e.fxActive(Fx::Xmod));
    e.state.fx = Fx::Off;
    button(e, 1.f);                   // hold on Off: everything off
    CHECK(e.state.fxHeld == 0 && e.state.fx == Fx::Off);
    Engine p;                         // held since before power-up: ignored
    p.init(48000);
    button(p, 1.f);
    CHECK(p.state.fx == Fx::Delay && p.state.fxHeld == 0);
}

// A kept effect holds its settings while the knobs drive another one, and waits for pickup on return.
static void testFxPickup() {
    Engine e;
    e.init(48000);
    e.state.fx = Fx::Filter;
    e.in.fxTime = 0.3f, e.in.fxAmount = 0.4f;
    run(e, 64);
    e.holdFx();
    e.pressFx();
    CHECK(e.state.fx == Fx::Delay);
    e.in.fxTime = 0.8f, e.in.fxAmount = 0.9f, e.in.cvTime = 5.f;
    run(e, 64);
    CHECK(std::fabs(e.state.fxStored[(int)Fx::Filter][0] - 0.3f) < 1e-6f);
    CHECK(std::fabs(e.state.fxStored[(int)Fx::Delay][0] - 0.8f) < 1e-6f);
    e.state.fx = Fx::Xmod;
    e.pressFx();                      // back on the filter
    run(e, 64);
    CHECK(std::fabs(e.state.fxStored[(int)Fx::Filter][0] - 0.3f) < 1e-6f);
    e.in.fxTime = 0.25f;              // passes 0.3
    run(e, 64);
    CHECK(std::fabs(e.state.fxStored[(int)Fx::Filter][0] - 0.25f) < 1e-6f);
    CHECK(std::fabs(e.state.fxStored[(int)Fx::Filter][1] - 0.4f) < 1e-6f);
}

// Off, and every effect at its neutral setting, pass the raw equation.
static void testFxDry() {
    for (Fx f : {Fx::Crush, Fx::Xmod, Fx::Delay}) {
        Engine e, dry;
        e.init(48000), dry.init(48000);
        e.state.fx = f, dry.state.fx = Fx::Off;
        e.in.fxTime = 0.f;
        bool same = true;
        for (int i = 0; i < 20000; i++) {
            float a, b, c, d;
            e.process(a, b), dry.process(c, d);
            same = same && a == c && b == d;
        }
        CHECK(same);
    }
}

// The control work is spread over 32 samples: every change still arrives on both channels within them.
static void testControlTiming() {
    Engine e;
    e.init(48000);
    e.state.fx = Fx::Delay;
    e.in.knob[K_PITCH] = 0.2f;
    run(e, 1);                        // the first sample has everything in place
    CHECK(std::fabs(e.rate(0) - std::exp2(8.f + 1.4f)) < 1.f && e.rate(0) == e.rate(1));
    run(e, 1000);
    e.in.knob[K_PITCH] = 0.8f, e.in.knob[K_ALGO] = 1.f;
    run(e, Engine::kControlEvery);
    CHECK(std::fabs(e.rate(0) - std::exp2(8.f + 5.6f)) < 1.f && e.rate(0) == e.rate(1));
    CHECK(e.algo(0) == kNumEquations - 1 && e.algo(1) == kNumEquations - 1);

    // A delay that comes back on with the button starts silent: nothing left over from last time, not even briefly.
    Engine d, dry;
    d.init(48000), dry.init(48000);
    d.in.fxTime = dry.in.fxTime = 0.f, d.in.fxAmount = dry.in.fxAmount = 1.f;
    dry.state.fx = Fx::Off;
    d.state.fx = Fx::Delay;
    run(d, 9600), run(dry, 9600);
    d.state.fx = Fx::Filter;
    run(d, 9600), run(dry, 9600);
    d.in.fxButton = true;
    run(d, 480), run(dry, 480);
    d.in.fxButton = false;
    bool silent = true;
    for (int i = 0; i < 400; i++) {   // under the shortest delay, 480 samples: only half of the dry sound
        const bool was = d.fxActive(Fx::Delay);
        float a, b, c, x;
        d.process(a, b), dry.process(c, x);
        if (was || d.fxActive(Fx::Delay)) silent = silent && std::fabs(a - 0.5f * c) < 1e-5f;
    }
    CHECK(silent && d.state.fx == Fx::Delay);
}

// clk and other, through custom programs: "clk", "255 - how far through the step" and "other".
static void testClockAndOther() {
    static CustomSet set;
    auto op = [](Op o, uint32_t d, uint32_t x, uint32_t y) { return (uint32_t)o | d << 8 | x << 16 | y << 24; };
    for (Program& p : set.program) {
        p = Program{};
        p.numConst = 1, p.constant[0] = 8, p.numOps = 2, p.result = 10;
        p.op[0] = op(Op::In, 9, 0, 0), p.op[1] = op(Op::Shr, 10, 9, 4);
        CHECK(checkProgram(p));
    }
    Program& hears = set.program[1];
    hears.numOps = 1, hears.op[0] = op(Op::In, 10, 0, 1);
    CHECK(checkProgram(hears));
    hears.op[0] = op(Op::In, 10, 0, 2);
    CHECK(!checkProgram(hears));      // no such input
    hears.op[0] = op(Op::In, 10, 0, 1);

    Engine e;
    e.init(40000);
    e.custom = &set;
    e.state.set = Set::Custom;
    e.state.fx = Fx::Off;
    auto wait = [&e](int n) { run(e, n); };
    auto pulse = [&e](bool clock, bool reset) { e.in.clock = clock, e.in.reset = reset; run(e, 1); e.in.clock = e.in.reset = false; };
    auto clk = [&e] { return e.clockFine() >> 8; };
    auto phase = [&e] { return e.clockFine() & 255; };
    pulse(true, false);               // the first pulse is step 0
    CHECK(clk() == 0 && phase() == 0);
    wait(3999), pulse(true, false);
    CHECK(clk() == 1 && phase() == 0);
    wait(2000);
    CHECK(clk() == 1 && phase() == 128);
    float a, b;
    e.process(a, b);
    CHECK(std::lround(a * 128.f) + 128 == 1);   // and the equation hears it
    wait(1998), pulse(true, false);
    CHECK(clk() == 2);
    wait(100000);                     // stopped: it holds, faded out
    CHECK(clk() == 2 && phase() == 255);
    pulse(false, true);               // reset while stopped: waits, and the next pulse is step 0
    CHECK(clk() == 0 && phase() == 255);
    wait(500), pulse(true, false);
    CHECK(clk() == 0 && phase() == 0);
    wait(2000);
    CHECK(phase() == 128);            // the gap wasn't taken for the tempo
    wait(1999), pulse(true, false);
    CHECK(clk() == 1);
    wait(3999), pulse(true, true);    // reset and clock together
    CHECK(clk() == 0 && phase() == 0);
    wait(3999), pulse(true, false), wait(40), pulse(false, true);   // reset 1 ms late
    CHECK(clk() == 0 && phase() < 5);
    wait(3958), pulse(true, false);
    CHECK(clk() == 1);
    for (int i = 0; i < 3; i++) wait(39999), pulse(true, false);    // ten times slower
    wait(20000);
    CHECK(phase() == 128);

    Engine o;                         // B hears A's last sample
    o.init(40000);
    o.custom = &set;
    o.state.set = Set::Custom;
    o.state.fx = Fx::Off;
    o.state.spread = Spread::Neighbour;
    o.in.spread = 1.f / (kNumEquations - 1);
    bool same = o.algo(0) == 0;
    float last = 0;
    for (int i = 0; i < 20000; i++) {
        o.process(a, b);
        if (i > 1) same = same && b == last;
        last = a;
    }
    CHECK(same && o.algo(1) == 1);
}

// Clock sync, over uneven pulses: the pattern counts pulses whatever PITCH says, and holds when they stop.
static void testClockSync() {
    for (Set set : {Set::GlitchStorm, Set::Originals})
        for (ClockSync sync : {ClockSync::Off, ClockSync::Split, ClockSync::Octaves})
            for (float pitch : {0.2f, 5.f / 7.f, 0.9f}) {
                Engine e;
                e.init(48000);
                e.state.set = set, e.state.sync = sync, e.state.fx = Fx::Off;
                e.in.knob[K_PITCH] = pitch;
                const bool split = sync == ClockSync::Split;
                for (int p = 0; p < 40; p++) {
                    e.in.reset = p == 20;      // together with the pulse: step 0
                    e.in.clock = true;
                    run(e, 1);
                    e.in.clock = e.in.reset = false;
                    const uint32_t step = p < 20 ? p : p - 20, at = e.songT(0);
                    const int n = 5990 + 10 * (p % 3);
                    run(e, n - 2);
                    const uint32_t end = e.songT(0);
                    run(e, 1);
                    if (sync == ClockSync::Off) {
                        CHECK(e.songT(0) == e.t(0));
                    } else if (p > 2) {
                        // Each pulse starts a power of two of t; within it, t goes on to just before the next.
                        uint32_t size = 2048;
                        if (!split) {
                            const float want = e.rate(0) * 6000.f / 48000.f;
                            size = 1u << (int)std::lround(std::log2(want));
                        }
                        CHECK(at == step * size);
                        CHECK(end / size == step);
                        if (!split || set == Set::Originals) CHECK(end % size > size * 98 / 100);
                    }
                }
                if (sync == ClockSync::Off) continue;
                const uint32_t held = e.songT(0) >> 11;
                run(e, 48000);
                if (split) CHECK(e.songT(0) >> 11 == held);
                e.in.clockPatched = false;     // pulled out: back to PITCH
                run(e, 1);
                CHECK(e.songT(0) == e.t(0));
            }
    // The rhythm-and-tone versions of our own set hold up at any mix of counters and speeds.
    unsigned long sum = 0;
    for (const Equation& q : kOriginals)
        for (uint32_t r : {1u, 100u, 256u, 5000u, 4000000u})
            for (uint32_t i = 0; i < 20000; i++) sum += q.split(i * 77u, i * 1234567u, r, q.aMax, q.bMax, q.cMax);
    CHECK(sum > 0);
}

static void testFilterAndGate() {
    Engine e;
    e.init(48000);
    e.in.knob[K_PITCH] = 1.f;
    e.state.fx = Fx::Filter;
    e.in.fxTime = 1.f;
    // Roughness (sample-to-sample steps) falls as the filter closes.
    auto rough = [&e]() {
        double sum = 0;
        float a, b, last = 0;
        run(e, 9600);
        for (int i = 0; i < 48000; i++) e.process(a, b), sum += (double)std::fabs(a - last), last = a;
        return sum;
    };
    const double open = rough();
    e.in.fxTime = 0.3f;
    CHECK(rough() < 0.2 * open);

    Engine g;
    g.init(48000);
    g.state.fx = Fx::Gate;
    g.in.fxTime = 0.3f, g.in.fxAmount = 0.f;
    run(g, 48000);
    CHECK(rmsA(g, 4800) < 0.001f);    // closed
    g.in.reset = true;                // RESET restarts the equation, and leaves the gate alone
    CHECK(rmsA(g, 2400) < 0.001f);
    g.in.reset = false;
    // A 1 ms trigger plucks it: sounds, then dies away. The same wherever it lands in the control cycle.
    float least = 9.f, most = 0.f;
    for (int late = 0; late < 32; late += 5) {
        run(g, 96000 + late);
        CHECK(rmsA(g, 2400) < 0.001f);
        g.in.reset = true, run(g, 1), g.in.reset = false;   // the same piece of the equation each time
        g.in.cvFx = 5.f, run(g, 48), g.in.cvFx = 0.f;
        const float r = rmsA(g, 2400);
        least = std::fmin(least, r), most = std::fmax(most, r);
    }
    CHECK(least > 0.05f && most < least * 1.1f);
    // An envelope that rises to 3 V in 50 ms only opens it part way: no pluck.
    auto firstMoments = [&g](float ms) {
        run(g, 96000);
        g.in.reset = true, run(g, 1), g.in.reset = false;
        double sum = 0;
        float a, b;
        for (int i = 0; i < 960; i++) {
            g.in.cvFx = std::fmin(3.f, 3.f * (float)i / (48.f * ms));
            g.process(a, b);
            sum += (double)(a * a);
        }
        g.in.cvFx = 0.f;
        return std::sqrt(sum / 960);
    };
    const double slow = firstMoments(50.f), fast = firstMoments(0.5f);
    CHECK(slow < 0.2 * fast);
    run(g, 96000);
    CHECK(rmsA(g, 4800) < 0.001f);
    g.in.cvFx = 5.f;                  // 5 V on AMOUNT = fully open
    run(g, 4800);
    CHECK(rmsA(g, 48000) > 0.1f);
    g.in.fxTime = 0.f, g.in.cvFx = 0.f;   // VCA: closes at once, and a trigger only opens it while it's high
    run(g, 2400);
    g.in.cvFx = 5.f, run(g, 48), g.in.cvFx = 0.f;
    run(g, 2400);
    CHECK(rmsA(g, 4800) < 0.001f);
}

// Everything on at once, at the extremes and with CV swept.
static void testFxChain() {
    for (float t : {0.f, 0.5f, 1.f})
        for (float amt : {0.f, 0.5f, 1.f})
            for (int eq = 0; eq < kNumEquations; eq += 3) {
                Engine e;
                e.init(40000);
                e.state.fxHeld = (1 << kNumFx) - 2;
                for (auto& s : e.state.fxStored) s[0] = t, s[1] = amt;
                e.in.fxTime = t, e.in.fxAmount = amt;
                e.in.knob[K_ALGO] = ((float)eq + 0.5f) / kNumEquations;
                e.in.knob[K_PITCH] = 1.f;
                for (int i = 0; i < 40; i++) {
                    e.in.cvTime = i % 2 ? 10.f : -10.f, e.in.reset = i % 5 == 0;
                    e.state.fx = (Fx)(i % kNumFx);
                    run(e, 500);
                }
            }
}

// The module's CV steadying: quiet at rest, quick when the CV really moves.
static void testSteady() {
    const float quiet = 0.002f;
    std::srand(1);
    auto noise = [] { return 0.0016f * ((float)std::rand() / (float)RAND_MAX - 0.5f); };   // +-0.8 mV: one ADC step
    float was = 1.f, now = 1.f, held = 1.f;
    double wasSq = 0, nowSq = 0;
    int moves = 0;
    for (int i = 0; i < 20000; i++) {
        const float x = 1.f + noise();
        was += (x - was) * 0.5f;
        now = steady::smooth(now, x, quiet);
        const float h = steady::hold(held, now, 0.0012f);
        if (h != held) moves++;
        held = h;
        wasSq += (double)((was - 1.f) * (was - 1.f)), nowSq += (double)((now - 1.f) * (now - 1.f));
    }
    std::printf("CV noise left at rest: %.0f%% of before, %d moves when held\n", 100. * std::sqrt(nowSq / wasSq), moves);
    CHECK(nowSq < wasSq * 0.16);
    CHECK(moves == 0);
    // A 1 V step at PITCH (0.33 V at the ADC): within 7 cents in 10 ms, under a cent in 100 ms.
    float y = 1.f;
    for (int i = 0; i < 10; i++) y = steady::smooth(y, 1.33f, quiet);
    CHECK(std::fabs(y - 1.33f) < 0.33f * 0.07f);
    for (int i = 0; i < 90; i++) y = steady::smooth(y, 1.33f, quiet);
    CHECK(std::fabs(y - 1.33f) < 0.33f / 1200.f);
}

int main() {
    testSteady();
    testEquationsSafe();
    testEquationsMove();
    testOriginals();
    testLinkedOffset();
    testDetuneDrifts();
    testNeighbour();
    testFreeModePickup();
    testReset();
    testDelayTime();
    testClockedDelay();
    testFxAll();
    testFxButton();
    testFxPickup();
    testFxDry();
    testControlTiming();
    testClockAndOther();
    testClockSync();
    testFilterAndGate();
    testFxChain();
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("all tests passed (%d equations)\n", kNumEquations);
    return 0;
}
