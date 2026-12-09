#pragma once
// Bytebeat equation library: GlitchStorm's 16 equations (Mitchell Hudson, rev. June 2024), ported to 32-bit.
// Each equation maps a time counter t and three small integers a, b, c to an 8-bit sample.
#include <cstdint>

namespace bytebeat {

using EquationFn = uint8_t (*)(uint32_t t, uint32_t a, uint32_t b, uint32_t c);

struct Equation {
    EquationFn fn;
    uint8_t aMin, aMax, bMin, bMax, cMin, cMax;  // knob ranges, as GlitchStorm's map()
};

extern const Equation kEquations[];
extern const int kNumEquations;

}  // namespace bytebeat
