// GlitchStorm's equations (~/Documents/Synth/glitch-storm/Glitch_Storm/equations.h), ported from the AVR.
//
// Two things the AVR tolerated are undefined or fatal on a 32-bit CPU, so every shift, modulo and divide goes
// through a helper that returns what the AVR's runtime returned:
//   - shifts by 32 or more: 0 (avr-gcc shifts in a loop, so everything falls out);
//   - x % 0: x, and x / 0: all ones (libgcc's AVR divide routines). On x86 or ARM these trap or crash.
// One difference remains: AVR `int` is 16 bits, so a few constant sub-expressions (c << b, 128 - b << ...)
// overflowed there and don't here. Those equations sound a little different from the Nano in some settings.
// Operator precedence is spelled out with parentheses; the original expression is in the comment above each.
#include "bytebeat/equations.h"

namespace bytebeat {
namespace {

inline uint32_t R(uint32_t x, uint32_t n) { return n < 32 ? x >> n : 0; }
inline uint32_t L(uint32_t x, uint32_t n) { return n < 32 ? x << n : 0; }
inline uint32_t M(uint32_t x, uint32_t y) { return y ? x % y : x; }
inline uint32_t D(uint32_t x, uint32_t y) { return y ? x / y : 0xFFFFFFFFu; }

// ((t & ((t >> a))) + (t | ((t >> b)))) & (t >> (c + 1)) | (t >> a) & (t * (t >> b))
uint8_t eq0(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (((t & R(t, a)) + (t | R(t, b))) & R(t, c + 1)) | (R(t, a) & (t * R(t, b)));
}

// t >> a + 1 << t % b * t * c
uint8_t eq1(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return L(R(t, a + 1), M(t, b) * t * c);
}

// t >> c ^ t & 37 | t + (t ^ t >> a) - t * ((t % a ? 2 : 6) & t >> b) ^ t << 1 & (t & b ? t >> 4 : t >> 10)
uint8_t eq2(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(t, c) ^ (t & 37)) |
           ((t + (t ^ R(t, a)) - t * ((M(t, a) ? 2u : 6u) & R(t, b))) ^ (L(t, 1) & ((t & b) ? R(t, 4) : R(t, 10))));
}

// b * t >> a ^ t & (37 - c) | t + ((t ^ t >> 11)) - t * ((t >> 6 ? 2 : a) & t >> (c + b)) ^ t << 1 & (t & 6 ? t >> 4 : t >> c)
uint8_t eq3(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(b * t, a) ^ (t & (37u - c))) |
           ((t + (t ^ R(t, 11)) - t * ((R(t, 6) ? 2u : a) & R(t, c + b))) ^ (L(t, 1) & ((t & 6) ? R(t, 4) : R(t, c))));
}

// c * t >> 2 ^ t & (30 - b) | t + ((t ^ t >> b)) - t * ((t >> 6 ? a : c) & t >> (a)) ^ t << 1 & (t & b ? t >> 4 : t >> c)
uint8_t eq4(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(c * t, 2) ^ (t & (30u - b))) |
           ((t + (t ^ R(t, b)) - t * ((R(t, 6) ? a : c) & R(t, a))) ^ (L(t, 1) & ((t & b) ? R(t, 4) : R(t, c))));
}

// ((t >> a & t) - (t >> a) + (t >> a & t)) + (t * ((t >> c) & b))
uint8_t eq5(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return ((R(t, a) & t) - R(t, a) + (R(t, a) & t)) + (t * (R(t, c) & b));
}

// t >> b & t ? t >> a : -t >> c
uint8_t eq6(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(t, b) & t) ? R(t, a) : R(0u - t, c);
}

// if (t > 65536) t = -65536;  (t >> a | c | t >> (t >> 16)) * b + ((t >> (b + 1)))
uint8_t eq7(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    const uint32_t u = t > 65536u ? 0u - 65536u : t;
    return (R(u, a) | c | R(u, R(u, 16))) * b + R(u, b + 1);
}

// ((t * (t >> a | t >> (a & c)) & b & t >> 8)) ^ (t & t >> c | t >> 6)
uint8_t eq8(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return ((t * (R(t, a) | R(t, a & c))) & b & R(t, 8)) ^ ((t & R(t, c)) | R(t, 6));
}

// ((t >> c) * 7 | (t >> a) * 8 | (t >> b) * 7) & (t >> 7)
uint8_t eq9(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(t, c) * 7 | R(t, a) * 8 | R(t, b) * 7) & R(t, 7);
}

// ((t >> a % (128 - b << (t >> (9 - c))))) * b * t >> (c * t << 4) * t >> 18
uint8_t eq10(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    const uint32_t x = R(t, M(a, L(128u - b, R(t, 9u - c))));
    return R(R(x * b * t, L(c * t, 4) * t), 18);
}

// (t * 12 & t >> a | t * b & t >> c | t * b & c / (b << 2)) - 2
uint8_t eq11(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (((t * 12) & R(t, a)) | ((t * b) & R(t, c)) | ((t * b) & D(c, L(b, 2)))) - 2;
}

// ((t * (t >> a) & (b * t >> 7) & (8 * t >> c)))
uint8_t eq12(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (t * R(t, a)) & R(b * t, 7) & R(8 * t, c);
}

// t >> c ^ t & 1 | t + (t ^ t >> 21) - t * ((t >> 4 ? b : a) & t >> (12 - (a >> 1))) ^ t << 1 & (a & 12 ? t >> 4 : t >> 10)
uint8_t eq13(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (R(t, c) ^ (t & 1)) |
           ((t + (t ^ R(t, 21)) - t * ((R(t, 4) ? b : a) & R(t, 12u - (a >> 1)))) ^
            (L(t, 1) & ((a & 12) ? R(t, 4) : R(t, 10))));
}

// ((t & (4 << a)) ? ((-t * (t ^ t) | (t >> b)) >> c) : (t >> 4) | ((t & (c << b)) ? t << 1 : t))
uint8_t eq14(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (t & L(4, a)) ? R(R(t, b), c) : (R(t, 4) | ((t & L(c, b)) ? L(t, 1) : t));
}

// ((t & (4 << a)) ? ((-t * (t ^ t) | (t >> b)) >> 3) : (t >> c) | ((t & (3 << b)) ? t << 1 : t))
uint8_t eq15(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    return (t & L(4, a)) ? R(R(t, b), 3) : (R(t, c) | ((t & L(3, b)) ? L(t, 1) : t));
}

}  // namespace

const Equation kEquations[] = {
    {eq0, 0, 8, 0, 12, 3, 10},   {eq1, 0, 10, 0, 14, 0, 14},  {eq2, 0, 12, 4, 20, 5, 12},
    {eq3, 6, 30, 0, 16, 0, 10},  {eq4, 0, 12, 0, 16, 0, 10},  {eq5, 0, 24, 0, 22, 0, 16},
    {eq6, 3, 10, 0, 28, 3, 10},  {eq7, 0, 10, 10, 22, 0, 8},  {eq8, 0, 12, 0, 20, 0, 20},
    {eq9, 0, 16, 0, 86, 0, 26},  {eq10, 0, 8, 0, 22, 0, 16},  {eq11, 0, 16, 0, 28, 3, 10},
    {eq12, 0, 18, 0, 28, 3, 10}, {eq13, 0, 18, 0, 28, 3, 10}, {eq14, 0, 8, 0, 12, 3, 10},
    {eq15, 0, 8, 0, 12, 3, 10},
};
const int kNumEquations = sizeof(kEquations) / sizeof(kEquations[0]);

}  // namespace bytebeat
