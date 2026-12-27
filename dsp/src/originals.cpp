// Our own 16 equations (2026-12-26), written from the ideas in viznut's analysis of bytebeat rather than from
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

namespace bytebeat {
namespace {

using u32 = uint32_t;

// Major pentatonic, in 24ths: any two notes sound fine together. Three octaves, then it wraps.
inline u32 pent(u32 n) {
    static const uint8_t kNotes[5] = {24, 27, 30, 36, 40};
    n %= 15;
    return (u32)kNotes[n % 5] << (n / 5);
}
inline u32 tri(u32 p) { p &= 255; return p < 128 ? 2 * p : 511 - 2 * p; }
// 0..255 level on a wave centred on 128, so a fade doesn't drag the DC along.
inline u32 vca(u32 w, u32 level) { return (u32)(128 + ((((int)(w & 255) - 128) * (int)level) >> 8)); }
inline u32 decay(u32 t, u32 n) { return 255 - ((t >> (n - 8)) & 255); }   // 255 to 0 over each 2^n samples (n >= 8)
// A mixer channel: n eighths of the wave, as a signed value. out() adds the channels up and clips.
inline int ch(u32 w, int n) { return ((int)(w & 255) - 128) * n; }
inline uint8_t out(int sum) { sum = 128 + sum / 8; return (uint8_t)(sum < 0 ? 0 : sum > 255 ? 255 : sum); }
inline u32 hash(u32 x) { x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; return x ^ (x >> 13); }
inline u32 ones(u32 x) { u32 n = 0; for (; x; x &= x - 1) ++n; return n; }

// 0 Plucks: an arpeggio c notes long that strides b scale steps at a time. a = step length.
uint8_t pluck(u32 t, u32 a, u32 b, u32 c) {
    return vca(t * pent((t >> a) % c * b) >> 3, decay(t, a));
}
// 1 Bit count: the melody is the number of 1s in the step number (a fractal). b = interval, c = how fast the tone moves.
uint8_t bitCount(u32 t, u32 a, u32 b, u32 c) {
    const u32 w = t * pent(ones(t >> a) * b) >> 3;
    return w ^ ((w >> 1) & (t >> c));
}
// 2 Gray: the step number in Gray code, so one bit of the pitch changes at a time. b = which bits, c = lowest note.
uint8_t gray(u32 t, u32 a, u32 b, u32 c) {
    const u32 s = t >> a;
    return (t * (((s ^ (s >> 1)) & b) + c)) & (128 | (t >> 6));
}
// 3 Drums: kick, hats from the bits of b, and a bass line that strides c. a = beat length.
uint8_t drums(u32 t, u32 a, u32 b, u32 c) {
    const u32 x = t & ((1u << a) - 1), h = t >> (a - 2);
    const u32 kick = vca(tri(2048 * x / (x + 500)), decay(t, a));
    const u32 hat = ((b >> (h & 7)) & 1) ? vca(hash(t), decay(t, a - 2) >> 1) : 128;
    const u32 bass = (t * pent((t >> a) * c % 5) >> 4) & 128 ? 255 : 0;
    return out(ch(kick, 7) + ch(hat, 6) + ch(bass, 2));
}
// 4 Chords: three overtone-gated voices in one of 8 chords (a). b, c = how fast they open.
uint8_t chords(u32 t, u32 a, u32 b, u32 c) {
    static const uint8_t kChord[8][3] = {{4, 5, 6}, {10, 12, 15}, {6, 8, 9}, {4, 6, 9},
                                         {8, 10, 15}, {4, 6, 7}, {5, 6, 8}, {2, 3, 8}};
    const uint8_t* k = kChord[a & 7];
    return ((t * k[0]) & (t >> b)) ^ ((t * k[1]) & (t >> (b + 1))) ^ ((t * k[2]) & (t >> c));
}
// 5 Ratchet: each step repeats 1, 2, 4 or 8 times, on one of four harmonics. b = pattern, c = pitch.
uint8_t ratchet(u32 t, u32 a, u32 b, u32 c) {
    static const uint8_t kMul[4] = {2, 3, 4, 6};
    const u32 h = hash(((t >> a) & 15) + 16 * b);
    return vca(t * c * kMul[(h >> 2) & 3] >> 1, decay(t, a - (h & 3)));
}
// 6 Swarm: three detuned pulse waves whose width breathes. a = pitch, b = breathing speed, c = detune.
uint8_t swarm(u32 t, u32 a, u32 b, u32 c) {
    const u32 p = t * a, w = 32 + (tri(t >> b) >> 1);
    const u32 q[3] = {p, p + (t * c >> 7), p - (t * c >> 8)};
    u32 sum = 0;
    for (u32 x : q) sum += (x & 255) < w ? 85 : 0;
    return sum;
}
// 7 Sync: a sawtooth restarted by a slower one, like oscillator hard sync. b = sweep speed, c = sweep depth.
uint8_t hardSync(u32 t, u32 a, u32 b, u32 c) {
    return ((t * a & 255) * (16 + (tri(t >> b) * c >> 4))) >> 4;
}
// 8 Talker: a formant that hops at each step, so a buzz seems to speak. b = step length, c = pattern.
uint8_t talker(u32 t, u32 a, u32 b, u32 c) {
    const u32 p = t * a & 255, s = t >> b;
    return vca(tri(p * (2 + ((s * c) ^ (s >> 2)) % 13)), 255 - p);
}
// 9 Euclid: b hits spread evenly over c steps, over a low pulse. a = step length.
uint8_t euclid(u32 t, u32 a, u32 b, u32 c) {
    const u32 s = t >> a, i = s % c;
    const u32 hit = i * b % c < b ? decay(t, a) : 0;
    return out(ch(vca(t * pent(i + s / c % 4) >> 3, hit), 7) + ch(vca(t * 24 >> 4, decay(t, a + 2)), 4));
}
// 10 Whistlers: t squared is a pitch that never stops rising, and aliasing folds it back down. c = tone under it.
uint8_t whistlers(u32 t, u32 a, u32 b, u32 c) {
    return (t * t >> a) ^ ((t * c) & (t >> b));
}
// 11 Bell: two-operator FM. a = carrier, b = modulator, c = how long it rings.
uint8_t bell(u32 t, u32 a, u32 b, u32 c) {
    const u32 e = decay(t, c);
    return vca(tri(t * a + (tri(t * b) * e >> 6)), 64 + (e * 3 >> 2));
}
// 12 Surf: noise and a tone trade places. a = noise pitch, b = wave length, c = tone.
uint8_t surf(u32 t, u32 a, u32 b, u32 c) {
    const u32 level = tri(t >> b);
    return vca(hash(t >> a), level) + vca(t * c, 255 - level) - 128;
}
// 13 Canon: a melody against itself, c + 1 times slower and an octave down. b = the melody.
uint8_t canon(u32 t, u32 a, u32 b, u32 c) {
    auto note = [=](u32 s) { return pent(((s * b) ^ (s >> 2)) % 10); };
    const u32 s = t >> a;
    return ((t * note(s) >> 3) & 128) / 2 + (tri(t * note(s / (c + 1)) >> 4) >> 1) + (((t * note(s) >> 2) & 64) >> 1);
}
// 14 Arcade: every step is a falling zap from a different height. a = how fast it falls, b = step length, c = height.
uint8_t arcade(u32 t, u32 a, u32 b, u32 c) {
    const u32 x = t & ((1u << b) - 1), h = hash((t >> b) & 7) & 7;
    return vca((x * (c + h) * 2 - (x * x >> (a + 6))) & 128 ? 224 : 32, decay(t, b));
}
// 15 Song: drums, bass and lead together. a = lead, b = bass line, c = tempo.
uint8_t song(u32 t, u32 a, u32 b, u32 c) {
    const u32 s = t >> c, x = t & ((2u << c) - 1);
    const u32 kick = vca(tri(2048 * x / (x + 500)), decay(t, c + 1));
    const u32 snare = (s & 3) == 2 ? vca(hash(t >> 1), decay(t, c)) : 128;
    const u32 bass = vca((t * pent((s >> 2) * b % 5) >> 4), decay(t, c));
    const u32 lead = vca((t * pent(5 + (ones(s * a & 63) + (s >> 4)) % 8) >> 3) & 128 ? 255 : 0, decay(t, c) >> 1);
    return out(ch(kick, 6) + ch(snare, 5) + ch(bass, 4) + ch(lead, 4));
}

}  // namespace

const Equation kOriginals[kNumEquations] = {
    {pluck, 9, 12, 1, 14, 2, 16},     {bitCount, 8, 12, 1, 7, 5, 12},  {gray, 8, 13, 1, 31, 1, 8},
    {drums, 10, 13, 0, 255, 0, 4},    {chords, 0, 7, 5, 12, 5, 13},    {ratchet, 11, 14, 0, 31, 1, 8},
    {swarm, 1, 12, 4, 11, 1, 40},     {hardSync, 1, 8, 4, 11, 1, 24},  {talker, 1, 6, 8, 13, 1, 31},
    {euclid, 8, 11, 1, 13, 5, 16},    {whistlers, 8, 18, 5, 12, 0, 15}, {bell, 1, 16, 1, 24, 9, 14},
    {surf, 0, 6, 4, 10, 1, 15},       {canon, 9, 12, 1, 15, 1, 4},     {arcade, 1, 8, 9, 13, 1, 24},
    {song, 1, 31, 1, 4, 9, 12},
};

}  // namespace bytebeat
