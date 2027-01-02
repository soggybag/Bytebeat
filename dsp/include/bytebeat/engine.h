#pragma once
// Bytebeat engine: two channels of bytebeat equations, linked or free, plus a chain of effects.
// Shared by the VCV Rack module (src/) and the Pico 2 firmware (later). No Rack or Pico headers here.
//
// Call order per audio sample: set `in` (knobs 0..1, CVs in volts, gate levels), call events when buttons are
// pressed, then process(). Control changes are applied every kControlEvery samples, a part at a time (see
// controlStep), so no single sample carries all of that work.
#include <cstdint>
#include <vector>

#include "bytebeat/equations.h"
#include "bytebeat/program.h"

namespace bytebeat {

enum Knob { K_ALGO, K_A, K_B, K_C, K_PITCH, K_CHANNEL_COUNT };   // per-channel knobs (stored per channel when free)

enum class Spread : uint8_t { Offset, Detune, Vars, Neighbour, Count };   // what SPREAD does to B when linked
// Bitcrush, cross-mod and delay light BIT, XOR and DLY; the filter lights XOR + BIT, the gate DLY + XOR (Engine::lights).
// Saved by number: don't reorder.
enum class Fx : uint8_t { Off, Crush, Xmod, Filter, Delay, Gate, Count };
constexpr int kNumFx = (int)Fx::Count;
enum class Set : uint8_t { GlitchStorm, Originals, Custom, Count };       // Custom: from the equation editor page
enum class CvTarget : uint8_t { Both, AOnly };                         // free mode: where the CVs go
// What CLOCK does to the equations, at 2048 of t per pulse (so t >> 11 counts pulses, as clk does). Equations that use
// clk already follow it, and are left alone.
enum class ClockSync : uint8_t {
    Off,        // t runs at PITCH; CLOCK only sets the delay time
    Split,      // CLOCK runs the rhythm, PITCH the tone
    Octaves,    // t runs at the octave of the clock nearest to PITCH: the equation as written, in time
    Count
};

struct Inputs {
    float knob[K_CHANNEL_COUNT] = {0.f, 0.5f, 0.5f, 0.5f, 0.5f};
    float spread = 0.f, fxTime = 0.5f, fxAmount = 0.f;               // shared knobs, 0..1
    float cvAlgo = 0.f, cvA = 0.f, cvB = 0.f, cvC = 0.f;             // volts, ±5 V = ±50 % (ALGO: ±5 V = ±8 steps)
    float cvPitch = 0.f;                                             // volts, 1 V/oct on top of the knob
    float cvFx = 0.f;                                                // volts, added to FX AMOUNT
    float cvSpread = 0.f, cvTime = 0.f;                              // volts, added to SPREAD / FX TIME
    bool reset = false, clock = false;                               // gate levels
    bool clockPatched = true;                                        // VCV: a cable is in CLOCK. The module can't tell
    bool fxButton = false;                                           // FX button level: tap = next, hold = keep on
};

// Everything that should survive a patch reload (VCV) or a power cycle (firmware, in flash).
struct State {
    bool linked = true;
    bool editB = false;                       // free mode: the knobs edit channel B
    Spread spread = Spread::Offset;
    Fx fx = Fx::Delay;                        // selected: always on, and TIME / AMOUNT (and their CVs) control it
    uint8_t fxHeld = 0;                       // bit n = effect n stays on when another one is selected
    float fxStored[kNumFx][2] = {{0.5f, 0.f}, {0.5f, 0.f}, {0.5f, 0.f}, {0.5f, 0.f}, {0.5f, 0.f}, {0.5f, 0.f}};  // TIME, AMOUNT
    CvTarget cvTarget = CvTarget::Both;
    Set set = Set::Originals;                 // what a new module starts with
    ClockSync sync = ClockSync::Off;          // here in what was padding: the firmware saves this struct as it is
    float stored[2][K_CHANNEL_COUNT] = {{0.f, 0.5f, 0.5f, 0.5f, 0.5f}, {0.f, 0.5f, 0.5f, 0.5f, 0.5f}};
};

struct Lights {
    uint8_t algo = 0;          // equation number of the channel shown (A when linked, the edited one when free)
    bool linked = true;
    bool editA = true, editB = true;
    // DLY / XOR / BIT lights as bits 4 / 2 / 1, blinking included: steady = selected only, a short wink every
    // second = kept on, fast blink = kept on and a knob hasn't caught its stored value yet.
    uint8_t fxBits = 4;
    bool pickupPending = false;  // a knob hasn't caught its stored value yet (free mode)
};

class Engine {
public:
    static constexpr int kControlEvery = 32;
    static constexpr float kMaxDelaySeconds = 2.f;
    static constexpr float kFxHoldSeconds = 0.6f;

    void init(float sampleRate);
    void process(float& outA, float& outB);   // ±1 each

    // Buttons
    void pressLink();    // toggle linked / free
    void pressEdit();    // free mode: edit A <-> B
    void pressFx();      // select the next effect (Off, then 1..5). in.fxButton does this on a tap...
    void holdFx();       // ...and this on a hold: keep the selected effect on, or release it. On Off: release all
    bool fxActive(Fx f) const { return f != Fx::Off && (state.fx == f || ((state.fxHeld >> (int)f) & 1)); }

    Inputs in;
    State state;
    const CustomSet* custom = nullptr;        // a loaded set, or none (then Set::Custom plays GlitchStorm)
    const Program* customFor(int eq) const { return state.set == Set::Custom && custom ? &custom->program[eq] : nullptr; }
    Lights lights() const;

    // Readouts for the UI / tests
    uint32_t t(int ch) const { return ch_[ch].t; }
    int algo(int ch) const { return ch_[ch].eq; }
    float rate(int ch) const { return ch_[ch].rate; }
    uint32_t songT(int ch) const { return ch_[ch].play; }       // the t the equation heard (its rhythm, when split)
    uint32_t clockFine() const { return clkFine_; }             // clk * 256 + how far through the step
    float delayTime(int ch) const { return delay_[ch].time; }   // seconds (slewed)

private:
    struct Channel {
        uint32_t t = 0;
        float frac = 0.f;
        float rate = 8000.f;                  // bytebeat samples per second
        int eq = 0;
        uint32_t a = 0, b = 0, c = 0;
        uint8_t sample = 128;
        uint32_t play = 0, pulseT = 0;        // what the equation heard; t at the last clock pulse
        uint32_t ratio = 256;                 // Split: how fast t runs against the clock's, in 256ths
        int octave = 0;                       // Octaves: above (or below) 2048 per pulse
    };
    struct Delay {
        std::vector<uint8_t> buf;
        uint32_t w = 0;
        float time = 0.25f;                   // seconds, slewed
        float lp = 0.f;                       // feedback low-pass state
        uint32_t filled = 0;                  // samples written since the delay came on (older ones are stale)
    };

    void controlStep(int slot);
    void countClock(bool resetEdge, bool clockEdge);
    bool synced() const { return state.sync != ClockSync::Off && clkSeen_ && in.clockPatched; }
    void updateSync(Channel& c);
    uint8_t play(int ch, const Equation& e);
    void updateA();
    void updateB();
    void resolve(int ch, const float knob[K_CHANNEL_COUNT], float cvScale);
    void pickup(const float raw[K_CHANNEL_COUNT]);
    void updateFx();
    void updateDelay();
    void updateFilter();
    void updateGate();
    void gateTrigger();
    void fxButton(bool down);
    float delayProcess(Delay& d, float x, float target, float amount);

    float fs_ = 48000.f;
    int slot_ = 0;                            // 0 .. kControlEvery - 1: which part of the control work is next
    bool primed_ = false;                     // the first sample after init() does all of it
    int fxOn_ = -1;                           // effects active at the last update, as bits
    Channel ch_[2];
    Runner runner_[2];
    Delay delay_[2];
    bool picked_[K_CHANNEL_COUNT] = {true, true, true, true, true};
    float lastRaw_[K_CHANNEL_COUNT] = {};
    bool lastReset_ = false, lastClock_ = false;
    uint32_t samplesSinceClock_ = 0, clockPeriod_ = 0;   // in output samples; 0 = no clock
    // clk in custom equations: steps counted at the CLOCK jack. Until the first pulse it runs from t instead.
    bool clkSeen_ = false, clkWait_ = false, clkLong_ = false;   // clkWait_: reset, and the next pulse is step 0
    uint32_t clkCount_ = 0, clkSince_ = 0, clkPeriod_ = 1, clkFine_ = 0;
    float delayTarget_ = 0.25f, fxTime_[kNumFx] = {}, fxAmount_[kNumFx] = {};   // with CV
    uint32_t offset_ = 0;                                // linked Offset mode: B's t = A's t + offset
    float slew_ = 0.f, lpK_ = 0.f;                       // delay-time slew and feedback low-pass coefficients
    uint32_t crushCount_ = 0;
    float crushHeld_[2] = {};
    bool fxPicked_[2] = {true, true};
    float lastFxRaw_[2] = {};
    bool fxWasDown_ = true, fxHoldFired_ = true;         // a press that began before power-up is ignored
    float fxDownTime_ = 0.f, fxClock_ = 0.f;             // seconds held; seconds since the last FX event
    bool fxCleared_ = false;                             // the last event released every effect: flash
    // Filter: a state-variable low-pass per channel.
    float cutoff_ = 0.5f, fltG_ = 0.1f, fltK_ = 2.f, fltA_ = 0.f, svf1_[2] = {}, svf2_[2] = {};
    // Low pass gate: one envelope for both channels.
    float gateEnv_ = 0.f, gateAttack_ = 0.f, gateDecay_ = 0.f, gateK_ = 0.f, gateLp1_[2] = {}, gateLp2_[2] = {};
    float gateDc_[2] = {}, dcK_ = 0.f;
    bool gateArmed_ = false;                             // the AMOUNT CV has been low: a fast rise plucks
    uint32_t gateRise_ = 0;                              // samples since it left low
    bool gateStruck_ = false, gateVca_ = false, delayWasOn_ = false;
};

}  // namespace bytebeat
