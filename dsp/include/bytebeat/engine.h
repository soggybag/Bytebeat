#pragma once
// Bytebeat engine: two channels of bytebeat equations, linked or free, plus one effect.
// Shared by the VCV Rack module (src/) and the Pico 2 firmware (later). No Rack or Pico headers here.
//
// Call order per audio sample: set `in` (knobs 0..1, CVs in volts, gate levels), call events when buttons are
// pressed, then process(). Control changes are applied every kControlEvery samples.
#include <cstdint>
#include <vector>

#include "bytebeat/equations.h"

namespace bytebeat {

enum Knob { K_ALGO, K_A, K_B, K_C, K_PITCH, K_CHANNEL_COUNT };   // per-channel knobs (stored per channel when free)

enum class Spread : uint8_t { Offset, Detune, Vars, Neighbour, Count };   // what SPREAD does to B when linked
enum class Fx : uint8_t { Delay, Xmod, Crush, Count };
enum class CvTarget : uint8_t { Both, AOnly };                         // free mode: where the CVs go

struct Inputs {
    float knob[K_CHANNEL_COUNT] = {0.f, 0.5f, 0.5f, 0.5f, 0.5f};
    float spread = 0.f, fxTime = 0.5f, fxAmount = 0.f;               // shared knobs, 0..1
    float cvAlgo = 0.f, cvA = 0.f, cvB = 0.f, cvC = 0.f;             // volts, ±5 V = ±50 % (ALGO: ±5 V = ±8 steps)
    float cvPitch = 0.f;                                             // volts, 1 V/oct on top of the knob
    float cvFx = 0.f;                                                // volts, added to FX AMOUNT
    float cvSpread = 0.f, cvTime = 0.f;                              // volts, added to SPREAD / FX TIME
    bool reset = false, clock = false;                               // gate levels
};

// Everything that should survive a patch reload (VCV) or a power cycle (firmware, in flash).
struct State {
    bool linked = true;
    bool editB = false;                       // free mode: the knobs edit channel B
    Spread spread = Spread::Offset;
    Fx fx = Fx::Delay;
    CvTarget cvTarget = CvTarget::Both;
    float stored[2][K_CHANNEL_COUNT] = {{0.f, 0.5f, 0.5f, 0.5f, 0.5f}, {0.f, 0.5f, 0.5f, 0.5f, 0.5f}};
};

struct Lights {
    uint8_t algo = 0;          // equation number of the channel shown (A when linked, the edited one when free)
    bool linked = true;
    bool editA = true, editB = true;
    Fx fx = Fx::Delay;
    bool pickupPending = false;  // a knob hasn't caught its stored value yet (free mode)
};

class Engine {
public:
    static constexpr int kControlEvery = 32;
    static constexpr float kMaxDelaySeconds = 2.f;

    void init(float sampleRate);
    void process(float& outA, float& outB);   // ±1 each

    // Buttons
    void pressLink();    // toggle linked / free
    void pressEdit();    // free mode: edit A <-> B
    void pressFx();      // next effect

    Inputs in;
    State state;
    Lights lights() const;

    // Readouts for the UI / tests
    uint32_t t(int ch) const { return ch_[ch].t; }
    int algo(int ch) const { return ch_[ch].eq; }
    float rate(int ch) const { return ch_[ch].rate; }
    float delayTime(int ch) const { return delay_[ch].time; }   // seconds (slewed)

private:
    struct Channel {
        uint32_t t = 0;
        float frac = 0.f;
        float rate = 8000.f;                  // bytebeat samples per second
        int eq = 0;
        uint32_t a = 0, b = 0, c = 0;
        uint8_t sample = 128;
    };
    struct Delay {
        std::vector<uint8_t> buf;
        uint32_t w = 0;
        float time = 0.25f;                   // seconds, slewed
        float lp = 0.f;                       // feedback low-pass state
    };

    void updateControls();
    void resolve(int ch, const float knob[K_CHANNEL_COUNT], float cvScale);
    void pickup(const float raw[K_CHANNEL_COUNT]);
    float delayProcess(Delay& d, float x, float target, float amount);

    float fs_ = 48000.f;
    int countdown_ = 0;
    Channel ch_[2];
    Delay delay_[2];
    bool picked_[K_CHANNEL_COUNT] = {true, true, true, true, true};
    float lastRaw_[K_CHANNEL_COUNT] = {};
    bool lastReset_ = false, lastClock_ = false;
    uint32_t samplesSinceClock_ = 0, clockPeriod_ = 0;   // in output samples; 0 = no clock
    float delayTarget_ = 0.25f, fxAmount_ = 0.f, fxTime_ = 0.5f;
    uint32_t offset_ = 0;                                // linked Offset mode: B's t = A's t + offset
    float slew_ = 0.f, lpK_ = 0.f;                       // delay-time slew and feedback low-pass coefficients
    uint32_t crushCount_ = 0;
    uint8_t crushHeld_[2] = {128, 128};
};

}  // namespace bytebeat
