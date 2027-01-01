#pragma once
// Panel controls on core 0: the two 74HC4051 muxes (8 knobs, 7 CVs), PITCH, and the three buttons.
// Knobs are smoothed with a small dead band (no flicker when untouched); CVs are steadied (steady.h) and calibrated
// to volts.

#include <cstdint>

#include "settings.h"

namespace controls {

struct Values {
    float knob[8];      // 0..1, indexed by pins::muxA (0 = fully CCW)
    float cv[7];        // volts, indexed by pins::muxB (ALGO, A, B, C, SPREAD, TIME, AMOUNT)
    float pitchCv;      // volts (1 V/oct)
    float rawCv[7];     // ADC volts, for calibration
    float rawPitch;
};

struct Button {
    bool down = false;          // debounced level
    bool pressed = false;       // went down during this scan
    bool released = false;      // went up during this scan
    uint32_t downSinceMs = 0;   // when it went down
};

void init();
void scan(const Calibration &cal, uint32_t nowMs);  // about 0.4 ms; call every 1 ms
const Values &values();
const Button &fx();
const Button &link();
const Button &edit();

}  // namespace controls
