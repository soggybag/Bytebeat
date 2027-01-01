// Bytebeat module firmware (board v0.1). Build: `make firmware` -> build/firmware/bytebeat.uf2
//
// The sound and control logic is the shared engine in dsp/ (the same code as the VCV plugin); this file only
// connects it to the panel, as src/Bytebeat.cpp does in VCV.
//
// Core 0: scans the controls every 1 ms, handles the buttons, drives the LEDs, saves settings to flash.
// Core 1: the audio at 48 kHz. The loop (gates, engine.process(), DC removal) works a few samples ahead; a timer
//         interrupt sends them to the MCP4822 on exact ticks.
//
// Panel gestures where VCV has a context menu (see firmware/README.md):
//   A/B while LINKED   next SPREAD mode (Offset, Detune, Vars, Neighbour), shown on the ALGO LEDs for 1.5 s
//   A/B held 1 s, FREE CV target: both channels <-> A only (STATUS flashes green = both, red = A only)
//   LINK at power-up   DC removal on / off (STATUS flashes green = on, red = off)
//   A/B at power-up    equation set: GlitchStorm -> our own -> custom, if loaded (STATUS flashes green, red, both).
//                      A newly loaded custom file is chosen by itself, with the same flash
//   FX at power-up     calibration, then LED brightness and colour balance
// FX itself (tap = next effect, hold = keep it on) is handled in the engine, blinking lights included.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "bytebeat/engine.h"
#include "controls.h"
#include "hardware/gpio.h"
#include "hardware/clocks.h"
#include "hardware/exception.h"
#include "hardware/pwm.h"
#include "hardware/structs/m33.h"
#include "hardware/structs/systick.h"
#include "mcp4822.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pins.h"
#include "settings.h"

namespace bb = bytebeat;

namespace {

constexpr float kSampleRate = static_cast<float>(BYTEBEAT_RATE);   // CMakeLists.txt: 192 MHz / 48 kHz = 4000 cycles
constexpr int kLightsEvery = 64;                // core 1 publishes the lights every 64 samples (1.6 ms)
constexpr uint32_t kSaveDelayMs = 3000;         // save once nothing has changed for 3 s
constexpr uint32_t kHoldMs = 1000;              // A/B long press
constexpr uint32_t kShortMs = 700;              // A/B: a release before this is a short press

// ---- Shared between the cores ------------------------------------------------------------------------------
// Core 0 -> core 1: the control values, through a sequence lock (core 1 retries if it caught a write half done).
std::atomic<uint32_t> g_inSeq{0};
bb::Inputs g_in;

// Core 0 -> core 1: events, as counters (core 1 acts on each increment).
std::atomic<uint32_t> g_evLink{0}, g_evEdit{0}, g_evSpread{0}, g_evCvTarget{0};
std::atomic<bool> g_dcBlock{true};

// Core 1 -> core 0: lights (packed) and a copy of the engine state for saving.
std::atomic<uint32_t> g_lights{0};
std::atomic<uint32_t> g_stateSeq{0};
bb::State g_stateCopy;

// For the serial readout: how hard core 1 works.
std::atomic<uint32_t> g_dry{0};                  // ticks with no sample ready: these can be heard
std::atomic<uint32_t> g_fewest{UINT32_MAX};      // fewest samples ready at a tick since the last print
std::atomic<uint32_t> g_busy{0}, g_samples{0}, g_slowest{0};   // cycles spent, samples made, the slowest sample

uint32_t packLights(const bb::Lights &l) {
    return l.algo | (l.linked << 8) | (l.editA << 9) | (l.editB << 10) | (static_cast<uint32_t>(l.fxBits) << 11) |
           (l.pickupPending << 14);
}

// ---- Core 1: audio -----------------------------------------------------------------------------------------
bb::Engine g_engine;  // owned by core 1 once it starts

// Samples made but not yet sent, as code A | code B << 16. Equations take longer on some samples than on others; with
// these in hand a slow one doesn't come out late. 16 samples = 0.33 ms.
constexpr uint32_t kAhead = 16;
volatile uint32_t g_ring[kAhead], g_made = 0, g_sent = 0;   // core 1 only: the loop writes g_made, the tick g_sent

void audioTick() {
    const uint32_t ready = g_made - g_sent;
    if (ready < g_fewest.load(std::memory_order_relaxed)) g_fewest.store(ready, std::memory_order_relaxed);
    if (ready) {
        const uint32_t s = g_ring[g_sent % kAhead];
        g_sent = g_sent + 1;
        mcp4822::latchAndQueue(static_cast<uint16_t>(s), static_cast<uint16_t>(s >> 16));
    } else {
        mcp4822::latch();   // the sample before is still to come out; nothing to follow it
        g_dry.store(g_dry.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    }
}

void core1_audio() {
    bb::Engine &e = g_engine;
    uint32_t seenLink = g_evLink, seenEdit = g_evEdit, seenSpread = g_evSpread,
             seenCvTarget = g_evCvTarget;
    const float dcK = std::exp(-2.f * 3.14159265f * 8.f / kSampleRate);  // 8 Hz high-pass, as VCV's DC removal
    float dcX[2] = {}, dcY[2] = {};
    int n = 0;
    m33_hw->demcr |= 1u << 24;      // TRCENA: turn on the DWT cycle counter, for the readout (each core has its own)
    m33_hw->dwt_ctrl |= 1u;         // CYCCNTENA
    mcp4822::startStream();
    bool ticking = false;
    while (true) {
        if (g_made - g_sent == kAhead) {
            if (!ticking) {   // the first samples are ready: start the sample clock, this core's SysTick
                ticking = true;
                exception_set_exclusive_handler(SYSTICK_EXCEPTION, audioTick);
                systick_hw->rvr = clock_get_hz(clk_sys) / BYTEBEAT_RATE - 1;
                systick_hw->cvr = 0;
                systick_hw->csr = 7;   // CPU clock, interrupt, on
            }
            while (g_made - g_sent == kAhead) tight_loop_contents();
        }
        const uint32_t began = m33_hw->dwt_cyccnt;

        if ((n % bb::Engine::kControlEvery) == 0) {  // the engine reads its inputs every 32 samples anyway
            for (;;) {
                const uint32_t s0 = g_inSeq.load(std::memory_order_acquire);
                if (s0 & 1) continue;
                const bool reset = e.in.reset, clock = e.in.clock;
                std::memcpy(static_cast<void *>(&e.in), &g_in, sizeof g_in);
                e.in.reset = reset, e.in.clock = clock;
                std::atomic_thread_fence(std::memory_order_acquire);
                if (g_inSeq.load(std::memory_order_relaxed) == s0) break;
            }
            for (; seenLink != g_evLink; ++seenLink) e.pressLink();
            for (; seenEdit != g_evEdit; ++seenEdit) e.pressEdit();
            for (; seenSpread != g_evSpread; ++seenSpread)
                e.state.spread = static_cast<bb::Spread>((static_cast<int>(e.state.spread) + 1) % static_cast<int>(bb::Spread::Count));
            for (; seenCvTarget != g_evCvTarget; ++seenCvTarget)
                e.state.cvTarget = e.state.cvTarget == bb::CvTarget::Both ? bb::CvTarget::AOnly : bb::CvTarget::Both;
        }

        e.in.reset = !gpio_get(pins::kGateReset);  // the transistor stages invert
        e.in.clock = !gpio_get(pins::kGateClock);

        float y[2];
        e.process(y[0], y[1]);
        uint16_t code[2];
        const bool dc = g_dcBlock.load(std::memory_order_relaxed);
        for (int i = 0; i < 2; ++i) {
            if (dc) {
                dcY[i] = y[i] - dcX[i] + dcK * dcY[i];
                dcX[i] = y[i];
                y[i] = dcY[i];
            }
            // +-1 -> +-5 V. The output stage inverts: OUT = 5.28 - 5 x Vdac, so code = 2112 - 400 x volts.
            const int c = scale::kDacZeroCode - static_cast<int>(std::lround(2000.f * y[i]));
            code[i] = static_cast<uint16_t>(c < 0 ? 0 : c > 4095 ? 4095 : c);
        }
        g_ring[g_made % kAhead] = code[0] | static_cast<uint32_t>(code[1]) << 16;
        g_made = g_made + 1;

        if (++n >= kLightsEvery * bb::Engine::kControlEvery) n = 0;
        if ((n % kLightsEvery) == 0) {
            g_lights.store(packLights(e.lights()), std::memory_order_relaxed);
            g_stateSeq.fetch_add(1, std::memory_order_relaxed);  // odd: writing
            std::atomic_thread_fence(std::memory_order_release);
            g_stateCopy = e.state;
            g_stateSeq.fetch_add(1, std::memory_order_release);  // even: done
        }

        const uint32_t took = m33_hw->dwt_cyccnt - began;   // ticks in between included
        g_busy.store(g_busy.load(std::memory_order_relaxed) + took, std::memory_order_relaxed);
        g_samples.store(g_samples.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        if (took > g_slowest.load(std::memory_order_relaxed)) g_slowest.store(took, std::memory_order_relaxed);
    }
}

// ---- Core 0 helpers ----------------------------------------------------------------------------------------
const unsigned kAlgoLeds[4] = {pins::kLedAlgo8, pins::kLedAlgo4, pins::kLedAlgo2, pins::kLedAlgo1};
const unsigned kFxLeds[3] = {pins::kLedDly, pins::kLedXor, pins::kLedBit};

// The LEDs are dimmed with PWM at about 146 kHz, far above hearing. At full brightness a pin just stays on.
constexpr uint16_t kLedTop = 1023;
uint16_t g_ledLevel = kLedTop + 1, g_greenLevel = kLedTop + 1, g_redLevel = kLedTop + 1;

void initLed(unsigned pin) {
    gpio_set_function(pin, GPIO_FUNC_PWM);
    const unsigned slice = pwm_gpio_to_slice_num(pin);
    pwm_set_wrap(slice, kLedTop);
    pwm_set_gpio_level(pin, 0);
    pwm_set_enabled(slice, true);
}

// Eyes judge brightness unevenly: the cube makes the knob feel even. Never quite dark.
void useLedSettings(const settings::Leds &l) {
    auto level = [&l](float share) {
        const float x = 0.2f + 0.8f * l.brightness * share;
        return static_cast<uint16_t>(std::lround(x * x * x * (kLedTop + 1)));
    };
    g_ledLevel = level(1.f);
    g_greenLevel = level(std::min(1.f, 2.f - 2.f * l.balance));
    g_redLevel = level(std::min(1.f, 2.f * l.balance));
}

void setLed(unsigned pin, bool on) {
    pwm_set_gpio_level(pin, !on ? 0 : pin == pins::kLedGreen ? g_greenLevel : pin == pins::kLedRed ? g_redLevel : g_ledLevel);
}

void showAlgo(int n) {
    for (int b = 0; b < 4; ++b) setLed(kAlgoLeds[b], (n >> (3 - b)) & 1);
}

void showStatus(bool green, bool red) {
    setLed(pins::kLedGreen, green);
    setLed(pins::kLedRed, red);
}

void allLeds(bool on) {
    for (unsigned p : kAlgoLeds) setLed(p, on);
    for (unsigned p : kFxLeds) setLed(p, on);
    showStatus(on, on);
}

void flashStatus(bool green, bool red, int times) {
    for (int i = 0; i < times; ++i) {
        showStatus(green, red);
        sleep_ms(150);
        showStatus(false, false);
        sleep_ms(150);
    }
}

bb::State readStateCopy() {
    bb::State s;
    for (;;) {
        const uint32_t s0 = g_stateSeq.load(std::memory_order_acquire);
        if (s0 & 1) continue;
        s = g_stateCopy;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (g_stateSeq.load(std::memory_order_relaxed) == s0) return s;
    }
}

// Saved-state comparison: stored knob values within 1 % count as unchanged (no save for every knob wobble).
bool sameState(const bb::State &a, const bb::State &b) {
    if (a.linked != b.linked || a.editB != b.editB || a.spread != b.spread || a.fx != b.fx || a.cvTarget != b.cvTarget ||
        a.fxHeld != b.fxHeld)
        return false;
    for (int f = 1; f < bb::kNumFx; ++f)  // only effects kept on: the others just follow the knobs
        for (int k = 0; k < 2; ++k)
            if (((a.fxHeld >> f) & 1) && std::fabs(a.fxStored[f][k] - b.fxStored[f][k]) > 0.01f) return false;
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < bb::K_CHANNEL_COUNT; ++k)
            if (std::fabs(a.stored[c][k] - b.stored[c][k]) > 0.01f) return false;
    return true;
}

// Scan the controls for `ms` milliseconds (lets the filters settle).
void settle(const Calibration &cal, int ms) {
    for (int i = 0; i < ms; ++i) {
        controls::scan(cal, to_ms_since_boot(get_absolute_time()));
        sleep_ms(1);
    }
}

// Wait for an A/B press (true) or an FX press (false, = skip), blinking `leds` meanwhile.
bool waitEditOrSkip(const Calibration &cal, const unsigned *leds, int nLeds) {
    for (uint32_t t = 0;; ++t) {
        controls::scan(cal, to_ms_since_boot(get_absolute_time()));
        for (int i = 0; i < nLeds; ++i) setLed(leds[i], (t / 250) & 1);
        if (controls::edit().pressed) return true;
        if (controls::fx().pressed) return false;
        sleep_ms(1);
    }
}

// Every LED on, following the A and B knobs. A/B keeps the result (true), FX puts back what was there (false).
bool adjustLeds(const Calibration &cal) {
    for (;;) {
        controls::scan(cal, to_ms_since_boot(get_absolute_time()));
        const controls::Values &v = controls::values();
        settings::Leds l;
        l.brightness = std::min(1.f, std::max(0.f, v.knob[pins::muxA::kA]));
        const float b = std::min(1.f, std::max(0.f, v.knob[pins::muxA::kB]));
        l.balance = std::fabs(b - 0.5f) < 0.03f ? 0.5f : b;   // the middle is easy to find
        useLedSettings(l);
        allLeds(true);
        if (controls::edit().pressed) {
            settings::leds = l;
            return true;
        }
        if (controls::fx().pressed) {
            useLedSettings(settings::leds);
            return false;
        }
        sleep_ms(1);
    }
}

// Hold FX at power-up. Step 1: nothing patched (every CV input at 0 V), press A/B: stores each CV's zero and
// PITCH's 0 V point. Step 2: exactly +2.000 V into PITCH, press A/B: stores PITCH's gain. Step 3: every LED on, the A knob
// sets the brightness and B the STATUS LED's red / green balance, press A/B to keep them. FX skips a step.
void calibrate(Settings &s) {
    printf("Calibration. Step 1: unpatch every CV input, then press A/B (FX skips).\n");
    allLeds(false);
    Calibration &cal = s.cal;
    bool changed = false;
    if (waitEditOrSkip(cal, kAlgoLeds, 4)) {
        settle(cal, 300);
        const controls::Values &v = controls::values();
        bool ok = std::fabs(v.rawPitch - scale::kPitchBias) < 0.25f;
        for (float r : v.rawCv) ok = ok && std::fabs(r - scale::kCvBias) < 0.25f;
        if (ok) {
            for (int c = 0; c < 7; ++c) cal.cvZero[c] = v.rawCv[c];
            cal.pitchZero = v.rawPitch;
            changed = true;
            printf("  zeros stored (PITCH %.4f V)\n", static_cast<double>(cal.pitchZero));
            flashStatus(true, false, 2);
        } else {
            printf("  out of range: is something patched? Not stored.\n");
            flashStatus(false, true, 4);
        }
    }
    allLeds(false);
    printf("Step 2: patch exactly +2.000 V into PITCH, then press A/B (FX skips).\n");
    if (waitEditOrSkip(cal, kFxLeds, 3)) {
        settle(cal, 300);
        const float perVolt = (controls::values().rawPitch - cal.pitchZero) / 2.f;
        if (std::fabs(perVolt + scale::kPitchGain) < 0.05f) {  // nominal -0.33 V/V
            cal.pitchPerVolt = perVolt;
            changed = true;
            printf("  PITCH gain stored: %.5f ADC V per V\n", static_cast<double>(perVolt));
            flashStatus(true, false, 2);
        } else {
            printf("  gain %.4f out of range: not stored\n", static_cast<double>(perVolt));
            flashStatus(false, true, 4);
        }
    }
    printf("Step 3: A = LED brightness, B = red / green balance, then press A/B (FX skips).\n");
    if (adjustLeds(cal)) {
        changed = true;
        printf("  LEDs stored: brightness %.2f, balance %.2f\n", static_cast<double>(settings::leds.brightness),
               static_cast<double>(settings::leds.balance));
        allLeds(false);
        flashStatus(true, false, 2);
    }
    allLeds(false);
    if (changed) settings::save(s);
    printf("Calibration done.\n");
}

}  // namespace

int main() {
    stdio_init_all();

    for (unsigned p : kAlgoLeds) initLed(p);
    for (unsigned p : kFxLeds) initLed(p);
    for (unsigned p : {pins::kLedGreen, pins::kLedRed}) initLed(p);
    for (unsigned p : {pins::kGateReset, pins::kGateClock}) gpio_init(p), gpio_set_dir(p, GPIO_IN);  // board pull-ups
    for (unsigned p : {pins::kSpare21, pins::kSpare22}) gpio_init(p), gpio_set_dir(p, GPIO_IN), gpio_pull_up(p);

    mcp4822::init();
    mcp4822::write(scale::kDacZeroCode, scale::kDacZeroCode);  // 0 V while starting up
    controls::init();

    Settings s;
    const bool loaded = settings::load(s);
    useLedSettings(settings::leds);

    // Power-up gestures: read the buttons after the debounce has settled.
    settle(s.cal, 30);
    if (controls::fx().down) calibrate(s);
    if (controls::link().down) {
        s.dcBlock = !s.dcBlock;
        settings::save(s);
        flashStatus(s.dcBlock, !s.dcBlock, 3);
        while (controls::link().down) settle(s.cal, 10);
    }
    // Custom equations: checked and copied to RAM here, before core 1 starts and the flash may be busy.
    static bb::CustomSet custom;
    const bool haveCustom = custom.load(reinterpret_cast<const uint8_t *>(XIP_BASE + bb::CustomSet::kFlashOffset),
                                        bb::CustomSet::kMaxBytes);
    if (haveCustom) g_engine.custom = &custom;

    // A file it hasn't seen before plays straight away, whether or not A/B is held. Otherwise A/B steps to the next set.
    const bool newFile = haveCustom && custom.crc != settings::customSeen;
    if (newFile || controls::edit().down) {
        const int sets = haveCustom ? 3 : 2;
        s.state.set = newFile ? bb::Set::Custom : static_cast<bb::Set>((static_cast<int>(s.state.set) + 1) % sets);
        if (newFile) settings::customSeen = custom.crc;
        settings::save(s);
        flashStatus(s.state.set != bb::Set::Originals, s.state.set != bb::Set::GlitchStorm, 3);
        while (controls::edit().down) settle(s.cal, 10);
        settle(s.cal, 2);  // use up the release, so it isn't a tap
    }
    printf("Bytebeat v0.1 firmware. Settings %s, DC removal %s, %s equations.\n", loaded ? "loaded" : "defaults",
           s.dcBlock ? "on" : "off", s.state.set == bb::Set::GlitchStorm ? "GlitchStorm" : s.state.set == bb::Set::Originals ? "original" : "custom");
    printf("Custom equations: %s.\n", haveCustom ? "loaded" : "none");

    g_dcBlock = s.dcBlock;
    g_engine.init(kSampleRate);
    g_engine.state = s.state;
    g_stateCopy = s.state;
    bb::State saved = s.state;
    multicore_launch_core1(core1_audio);

    int algoIdx = 0;                    // ALGO knob -> equation, with hysteresis
    uint32_t overlayUntil = 0;          // SPREAD mode overlay on the ALGO LEDs
    bool holdFired = false;             // A/B long press already acted
    bb::State lastSeen = s.state;      // settings: the state at the last check
    uint32_t changedAt = 0, nextSaveCheck = 0, nextPrint = 0;

    while (true) {
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        controls::scan(s.cal, now);
        const controls::Values &v = controls::values();

        // ALGO: stay on an equation until the knob is a quarter step past its edges (no flicker between two).
        const float pos = v.knob[pins::muxA::kAlgo] * bb::kNumEquations;
        if (pos < algoIdx - 0.25f || pos > algoIdx + 1.25f)
            algoIdx = std::min(bb::kNumEquations - 1, std::max(0, static_cast<int>(pos)));

        g_inSeq.fetch_add(1, std::memory_order_acquire);  // odd: writing
        std::atomic_thread_fence(std::memory_order_release);
        g_in.knob[bb::K_ALGO] = (algoIdx + 0.5f) / bb::kNumEquations;
        g_in.knob[bb::K_A] = v.knob[pins::muxA::kA];
        g_in.knob[bb::K_B] = v.knob[pins::muxA::kB];
        g_in.knob[bb::K_C] = v.knob[pins::muxA::kC];
        g_in.knob[bb::K_PITCH] = v.knob[pins::muxA::kPitch];
        g_in.spread = v.knob[pins::muxA::kSpread];
        g_in.fxButton = controls::fx().down;
        g_in.fxTime = v.knob[pins::muxA::kTime];
        g_in.fxAmount = v.knob[pins::muxA::kAmount];
        g_in.cvAlgo = v.cv[pins::muxB::kAlgo];
        g_in.cvA = v.cv[pins::muxB::kA];
        g_in.cvB = v.cv[pins::muxB::kB];
        g_in.cvC = v.cv[pins::muxB::kC];
        g_in.cvSpread = v.cv[pins::muxB::kSpread];
        g_in.cvTime = v.cv[pins::muxB::kTime];
        g_in.cvFx = v.cv[pins::muxB::kAmount];
        g_in.cvPitch = v.pitchCv;
        g_inSeq.fetch_add(1, std::memory_order_release);  // even: done

        // Buttons.
        const uint32_t lights = g_lights.load(std::memory_order_relaxed);
        const bool linked = lights & (1u << 8);
        if (controls::link().pressed) g_evLink.fetch_add(1);
        const controls::Button &ab = controls::edit();
        if (linked) {
            if (ab.pressed) {
                g_evSpread.fetch_add(1);
                overlayUntil = now + 1500;
            }
        } else {
            if (ab.pressed) holdFired = false;
            if (ab.down && !holdFired && now - ab.downSinceMs >= kHoldMs) {
                holdFired = true;
                g_evCvTarget.fetch_add(1);
                sleep_ms(5);  // let core 1 apply it, then show the new target
                const bool both = readStateCopy().cvTarget == bb::CvTarget::Both;
                flashStatus(both, !both, 2);
            }
            if (ab.released && !holdFired && now - ab.downSinceMs < kShortMs) g_evEdit.fetch_add(1);
        }

        // LEDs.
        if (now < overlayUntil) {
            const int mode = static_cast<int>(readStateCopy().spread);  // ALGO 8 = Offset .. ALGO 1 = Neighbour
            for (int b = 0; b < 4; ++b) setLed(kAlgoLeds[b], b == mode);
        } else {
            showAlgo(lights & 0xFF);
        }
        const int fx = (lights >> 11) & 7;
        for (int i = 0; i < 3; ++i) setLed(kFxLeds[i], (fx >> (2 - i)) & 1);  // DLY = 4, XOR = 2, BIT = 1
        // STATUS: green = editing A, red = editing B, amber = linked; blinks while a knob waits for pickup.
        const bool blinkOff = (lights & (1u << 14)) && ((now / 125) & 1);
        showStatus((lights & (1u << 9)) && !blinkOff, (lights & (1u << 10)) && !blinkOff);

        // Save settings a few seconds after the last change (checked every 250 ms).
        if (now >= nextSaveCheck) {
            nextSaveCheck = now + 250;
            const bb::State cur = readStateCopy();
            if (!sameState(cur, lastSeen)) changedAt = now;  // still changing: wait
            lastSeen = cur;
            if (!sameState(cur, saved) && now - changedAt >= kSaveDelayMs) {
                s.state = cur;
                settings::save(s);
                saved = cur;
            }
        }

        if (now >= nextPrint) {
            nextPrint = now + 2000;
            static uint32_t busy0 = 0, samples0 = 0;
            const uint32_t busy = g_busy, samples = g_samples, made = samples - samples0;
            const float pc = 100.f * kSampleRate / static_cast<float>(clock_get_hz(clk_sys));   // of a sample's time
            printf("eq %d  load %.1f%%  slowest %.0f%%  fewest ready %lu of %lu  dry %lu\n", static_cast<int>(lights & 0xFF),
                   static_cast<double>(made ? pc * static_cast<float>(busy - busy0) / static_cast<float>(made) : 0.f),
                   static_cast<double>(pc * static_cast<float>(g_slowest.exchange(0))),
                   static_cast<unsigned long>(g_fewest.exchange(UINT32_MAX)), static_cast<unsigned long>(kAhead),
                   static_cast<unsigned long>(g_dry.load()));
            busy0 = busy, samples0 = samples;
            const bb::State st = readStateCopy();
            const bool waiting = !sameState(st, saved);
            printf("  start %s%s%s  %s  fx %d kept %02x  saves %lu bad %lu%s\n", loaded ? "saved" : "DEFAULTS",
                   settings::secondRead ? " (2nd read)" : "", s.cal.pitchPerVolt == -scale::kPitchGain ? " UNCALIBRATED" : "",
                   st.linked ? "linked" : "free", static_cast<int>(st.fx), static_cast<unsigned>(st.fxHeld),
                   static_cast<unsigned long>(settings::saves), static_cast<unsigned long>(settings::badWrites),
                   waiting ? "  (change not saved yet)" : "");
        }
        sleep_ms(1);
    }
}
