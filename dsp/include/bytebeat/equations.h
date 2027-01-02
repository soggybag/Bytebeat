#pragma once
// Bytebeat equation library, two sets of 16: GlitchStorm's (Mitchell Hudson, rev. June 2024), ported to 32-bit,
// and our own (originals.cpp).
// Each equation maps a time counter t and three small integers a, b, c to an 8-bit sample.
#include <cstdint>

namespace bytebeat {

using EquationFn = uint8_t (*)(uint32_t t, uint32_t a, uint32_t b, uint32_t c);

// The same equation with its rhythm and its tone on separate counters, for CLOCK sync: t runs at PITCH and makes the
// tone, s counts 2048 per clock pulse and makes the steps and fades. r is how fast t runs against s, in 256ths, for
// tones that are worked out from the place in the step. split(t, t, 256, ...) is fn(t, ...).
using SplitFn = uint8_t (*)(uint32_t t, uint32_t s, uint32_t r, uint32_t a, uint32_t b, uint32_t c);

struct Equation {
    EquationFn fn;
    uint8_t aMin, aMax, bMin, bMax, cMin, cMax;  // knob ranges, as GlitchStorm's map()
    SplitFn split = nullptr;                     // Originals only
};

constexpr int kNumEquations = 16;
extern const Equation kEquations[kNumEquations];   // GlitchStorm
extern const Equation kOriginals[kNumEquations];

}  // namespace bytebeat
