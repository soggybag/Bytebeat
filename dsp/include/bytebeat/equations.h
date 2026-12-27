#pragma once
// Bytebeat equation library, two sets of 16: GlitchStorm's (Mitchell Hudson, rev. June 2024), ported to 32-bit,
// and our own (originals.cpp).
// Each equation maps a time counter t and three small integers a, b, c to an 8-bit sample.
#include <cstdint>

namespace bytebeat {

using EquationFn = uint8_t (*)(uint32_t t, uint32_t a, uint32_t b, uint32_t c);

struct Equation {
    EquationFn fn;
    uint8_t aMin, aMax, bMin, bMax, cMin, cMax;  // knob ranges, as GlitchStorm's map()
};

constexpr int kNumEquations = 16;
extern const Equation kEquations[kNumEquations];   // GlitchStorm
extern const Equation kOriginals[kNumEquations];

}  // namespace bytebeat
