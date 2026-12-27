#pragma once
// Building blocks the equations share: our own set (originals.cpp) and custom equations (program.cpp).
// web/compiler.js has the same functions in JavaScript; tests/custom.bin checks that the two agree.
#include <cstdint>

namespace bytebeat {
namespace ops {

using u32 = uint32_t;

// Shifts of 32 or more give 0, x / 0 all ones and x % 0 x, as on the AVR that GlitchStorm ran on.
inline u32 shl(u32 x, u32 n) { return n < 32 ? x << n : 0; }
inline u32 shr(u32 x, u32 n) { return n < 32 ? x >> n : 0; }
inline u32 divide(u32 x, u32 y) { return y ? x / y : 0xFFFFFFFFu; }
inline u32 modulo(u32 x, u32 y) { return y ? x % y : x; }

// Major pentatonic, in 24ths: any two notes sound fine together. Three octaves, then it wraps.
inline u32 pent(u32 n) {
    static constexpr uint8_t kNotes[15] = {24, 27, 30, 36, 40, 48, 54, 60, 72, 80, 96, 108, 120, 144, 160};
    return kNotes[n % 15];
}
inline u32 tri(u32 p) { p &= 255; return p < 128 ? 2 * p : 511 - 2 * p; }
// 0..255 level on a wave centred on 128, so a fade doesn't drag the DC along.
inline u32 vca(u32 w, u32 level) { return (u32)(128 + ((((int)(w & 255) - 128) * (int)(level & 255)) >> 8)); }
inline u32 decay(u32 t, u32 n) { return 255 - (shr(t, n - 8) & 255); }   // 255 to 0 over each 2^n samples (n >= 8)
inline u32 hash(u32 x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; return x ^ (x >> 13); }
inline u32 ones(u32 x) {
    x -= (x >> 1) & 0x55555555u;
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);
    return (((x + (x >> 4)) & 0x0F0F0F0Fu) * 0x01010101u) >> 24;
}
// A mixer: gain() is a wave at n eighths, as a signed value; add those up and out() turns the sum into a sample.
inline u32 gain(u32 w, u32 n) { return ((w & 255) - 128) * n; }
inline u32 out(u32 sum) {
    const int s = 128 + (int32_t)sum / 8;
    return (u32)(s < 0 ? 0 : s > 255 ? 255 : s);
}

}  // namespace ops
}  // namespace bytebeat
