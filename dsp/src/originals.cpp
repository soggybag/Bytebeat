// Our own 16 equations (2026-12-26; 10 to 15 replaced 2027-01-01), written from the ideas in viznut's analysis of bytebeat rather than from
// existing formulas:
//   - t * k is a sawtooth at k x (rate / 256). Pitches whose k are in simple ratios sound in tune.
//   - t >> n is a clock: it counts once every 2^n samples, and every clock made this way stays in time with the
//     others. At PITCH's default (8192 Hz), n = 10 is 8 steps a second, n = 12 is 2.
//   - Arithmetic on a slow clock (multiply, modulo, xor, counting bits) makes a melody or a rhythm that repeats at
//     several scales at once.
//   - & and ^ between a fast and a slow counter switch overtones on and off.
// Each has a step or speed control, and two that change the pattern or the tone. As in equations.cpp, everything is
// unsigned 32-bit, with no divide by zero and no shift of 32 or more anywhere in the knob ranges.
#include "bytebeat/equations.h"
#include "bytebeat/ops.h"

namespace bytebeat {
namespace {

using namespace ops;

// t makes the tone; s makes the steps, fades and slow movement. They are the same counter unless CLOCK sync splits
// them (equations.h). Where the tone comes from the place in the step, r (256 = same speed) scales its phase.

// 0 Plucks: an arpeggio c notes long that strides b scale steps at a time. a = step length.
uint8_t pluck(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    return vca(t * pent((s >> a) % c * b) >> 3, decay(s, a));
}
// 1 Bit count: the melody is the number of 1s in the step number (a fractal). b = interval, c = how fast the tone moves.
uint8_t bitCount(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 w = t * pent(ones(s >> a) * b) >> 3;
    return w ^ ((w >> 1) & (s >> c));
}
// 2 Gray: the step number in Gray code, so one bit of the pitch changes at a time. b = which bits, c = lowest note.
uint8_t gray(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 n = s >> a;
    return (t * (((n ^ (n >> 1)) & b) + c)) & (128 | (s >> 6));
}
// 3 Drums: kick, hats from the bits of b, and a bass line that strides c. a = beat length.
uint8_t drums(u32 t, u32 s, u32 r, u32 a, u32 b, u32 c) {
    const u32 x = s & ((1u << a) - 1), h = s >> (a - 2);
    const u32 kick = vca(tri(2048 * x / (x + 500) * r >> 8), decay(s, a));
    const u32 hat = ((b >> (h & 7)) & 1) ? vca(hash(t), decay(s, a - 2) >> 1) : 128;
    const u32 bass = (t * pent((s >> a) * c % 5) >> 4) & 128 ? 255 : 0;
    return out(gain(kick, 7) + gain(hat, 6) + gain(bass, 2));
}
// 4 Chords: three overtone-gated voices in one of 8 chords (a). b, c = how fast they open.
uint8_t chords(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    static const uint8_t kChord[8][3] = {{4, 5, 6}, {10, 12, 15}, {6, 8, 9}, {4, 6, 9},
                                         {8, 10, 15}, {4, 6, 7}, {5, 6, 8}, {2, 3, 8}};
    const uint8_t* k = kChord[a & 7];
    return ((t * k[0]) & (s >> b)) ^ ((t * k[1]) & (s >> (b + 1))) ^ ((t * k[2]) & (s >> c));
}
// 5 Ratchet: each step repeats 1, 2, 4 or 8 times, on one of four harmonics. b = pattern, c = pitch.
uint8_t ratchet(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    static const uint8_t kMul[4] = {2, 3, 4, 6};
    const u32 h = hash(((s >> a) & 15) + 16 * b);
    return vca(t * c * kMul[(h >> 2) & 3] >> 1, decay(s, a - (h & 3)));
}
// 6 Swarm: three detuned pulse waves whose width breathes. a = pitch, b = breathing speed, c = detune.
uint8_t swarm(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 p = t * a, w = 32 + (tri(s >> b) >> 1);
    const u32 q[3] = {p, p + (t * c >> 7), p - (t * c >> 8)};
    u32 sum = 0;
    for (u32 x : q) sum += (x & 255) < w ? 85 : 0;
    return sum;
}
// 7 Sync: a sawtooth restarted by a slower one, like oscillator hard sync. b = sweep speed, c = sweep depth.
uint8_t hardSync(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    return ((t * a & 255) * (16 + (tri(s >> b) * c >> 4))) >> 4;
}
// 8 Talker: a formant that hops at each step, so a buzz seems to speak. b = step length, c = pattern.
uint8_t talker(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 p = t * a & 255, n = s >> b;
    return vca(tri(p * (2 + ((n * c) ^ (n >> 2)) % 13)), 255 - p);
}
// 9 Euclid: b hits spread evenly over c steps, over a low pulse. a = step length.
uint8_t euclid(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 n = s >> a, i = n % c;
    const u32 hit = i * b % c < b ? decay(s, a) : 0;
    return out(gain(vca(t * pent(i + n / c % 4) >> 3, hit), 7) + gain(vca(t * 24 >> 4, decay(s, a + 2)), 4));
}
// 10 Chirps: each step is a bird call, rising or falling. a = how far it sweeps, b = step length, c = steps in the loop.
uint8_t chirps(u32 t, u32 s, u32 r, u32 a, u32 b, u32 c) {
    const u32 x = s & ((1u << b) - 1), h = hash((s >> b) % c);
    const u32 d = (h >> 4) & 1 ? x : (1u << b) - x;
    return vca(tri(((x * pent(h % 10) >> 2) + (d * d >> a)) * r >> 8), decay(s, b));
}
// 11 Gamelan: a melody on two-operator FM bells. a = step length, b = melody, c = modulator, in quarters of the pitch.
uint8_t gamelan(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    const u32 n = pent((s >> a) * b % 11), e = decay(s, a);
    return vca(tri((t * n >> 3) + (tri(t * n * c >> 5) * e >> 6)), e);
}
// 12 Arcade: each step falls, rises, warbles or plays a quick arpeggio. a = bend, b = step length, c = which 8 steps.
uint8_t arcade(u32 t, u32 s, u32 r, u32 a, u32 b, u32 c) {
    const u32 x = s & ((1u << b) - 1), h = hash(((s >> b) & 7) + 8 * c), n = 2 + ((h >> 4) & 15), g = x * x >> (a + 5);
    u32 p;
    switch (h & 3) {
        case 0: p = x * n * 2 - g; break;
        case 1: p = x * n + g; break;
        case 2: p = x * n + tri(x >> a) * 4; break;
        default: p = x * pent((x >> (b - 2)) * 2 + ((h >> 4) & 3)) >> 2;
    }
    return vca((p * r >> 8) & 128 ? 224 : 32, decay(s, b));
}
// 13 Drawbars: an organ. Each bit of b is a drawbar: 1, 2, 3, 4 and 8 times the pitch. a = step length, c = melody.
uint8_t drawbars(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    static const uint8_t kHarmonic[5] = {1, 2, 3, 4, 8};
    const u32 p = t * pent((s >> a) * c % 11);
    u32 m = 0;
    for (int k = 0; k < 5; k++) m += (b >> k) & 1 ? tri(p * kHarmonic[k] >> 4) - 128 : 0;
    return vca(out(m * 4), 96 + (decay(s, a) >> 1));
}
// 14 Tape chop: a tune cut up, so that pieces jump, double and run backwards. a = piece length, b = the cut, c = tone.
uint8_t tapeChop(u32 t, u32 s, u32 r, u32 a, u32 b, u32 c) {
    const u32 q = hash(((s >> a) & 7) + 8 * b), v = (q & 3) == 0 ? ~s : q & 4 ? s * 2 : s;
    const u32 u = (v & ((1u << a) - 1)) + (((q >> 4) & 7) << a), w = (u * pent(u >> (a - 1)) >> 3) * r >> 8;
    return w ^ ((w >> 1) & (u >> c));
}
// 15 Strum: three-note chords, one string after another. a = chord length, b = which chords, c = how slow the strum.
uint8_t strum(u32 t, u32 s, u32, u32 a, u32 b, u32 c) {
    static const uint8_t kRoot[8] = {24, 32, 36, 27, 40, 48, 54, 64};
    const u32 h = hash(((s >> a) & 3) + 4 * b), n = kRoot[h & 7], late = c << (a - 6);
    const u32 y = t - late, z = y - late, sy = s - late, sz = sy - late;
    return out(gain(vca(t * n >> 3, decay(s, a)), 3) + gain(vca(y * n * 3 >> 4, decay(sy, a)), 3) +
               gain(vca(z * n * (h & 8 ? 5 : 7) >> 4, decay(sz, a)), 3));
}

template <SplitFn F>
uint8_t together(u32 t, u32 a, u32 b, u32 c) { return F(t, t, 256, a, b, c); }

}  // namespace

const Equation kOriginals[kNumEquations] = {
    {together<pluck>, 9, 12, 1, 14, 2, 16, pluck},
    {together<bitCount>, 8, 12, 1, 7, 5, 12, bitCount},
    {together<gray>, 8, 13, 1, 31, 1, 8, gray},
    {together<drums>, 10, 13, 0, 255, 0, 4, drums},
    {together<chords>, 0, 7, 5, 12, 5, 13, chords},
    {together<ratchet>, 11, 14, 0, 31, 1, 8, ratchet},
    {together<swarm>, 1, 12, 4, 11, 1, 40, swarm},
    {together<hardSync>, 1, 8, 4, 11, 1, 24, hardSync},
    {together<talker>, 1, 6, 8, 13, 1, 31, talker},
    {together<euclid>, 8, 11, 1, 13, 5, 16, euclid},
    {together<chirps>, 4, 12, 9, 13, 1, 16, chirps},
    {together<gamelan>, 9, 13, 1, 14, 1, 24, gamelan},
    {together<arcade>, 1, 8, 9, 13, 0, 31, arcade},
    {together<drawbars>, 9, 14, 1, 31, 1, 12, drawbars},
    {together<tapeChop>, 10, 13, 0, 31, 4, 12, tapeChop},
    {together<strum>, 10, 14, 0, 31, 0, 24, strum},
};

}  // namespace bytebeat
