// The module's two built-in sets as text, to start from. web/test.mjs checks every one against the C++ version.
const set = (name, rows) => ({ name, eqs: rows.map(([n, lo, hi, src]) => ({ name: n, src, lo, hi })) });

export const ORIGINALS = set('Originals', [
  ['Plucks', [9, 1, 2], [12, 14, 16], `// An arpeggio c notes long. b = stride, a = step length
s = t >> a;
vca(t * pent(s % c * b) >> 3, decay(t, a))`],
  ['Bit count', [8, 1, 5], [12, 7, 12], `// The melody is the number of 1s in the step number
w = t * pent(ones(t >> a) * b) >> 3;
w ^ (w >> 1 & t >> c)`],
  ['Gray', [8, 1, 1], [13, 31, 8], `// One bit of the pitch changes at a time
s = t >> a;
t * (((s ^ s >> 1) & b) + c) & (128 | t >> 6)`],
  ['Drums', [10, 0, 0], [13, 255, 4], `// Kick, hats from the bits of b, and a bass line
x = t & (1 << a) - 1;
kick = vca(tri(2048 * x / (x + 500)), decay(t, a));
h = t >> a - 2;
hat = b >> (h & 7) & 1 ? vca(hash(t), decay(t, a - 2) >> 1) : 128;
bass = t * pent((t >> a) * c % 5) >> 4 & 128 ? 255 : 0;
out(gain(kick, 7) + gain(hat, 6) + gain(bass, 2))`],
  ['Chords', [0, 5, 5], [7, 12, 13], `// Three voices whose overtones open at different speeds
x = [4, 10, 6, 4, 8, 4, 5, 2][a];
y = [5, 12, 8, 6, 10, 6, 6, 3][a];
z = [6, 15, 9, 9, 15, 7, 8, 8][a];
(t * x & t >> b) ^ (t * y & t >> b + 1) ^ (t * z & t >> c)`],
  ['Ratchet', [11, 0, 1], [14, 31, 8], `// Each step repeats 1, 2, 4 or 8 times
h = hash((t >> a & 15) + 16 * b);
vca(t * c * [2, 3, 4, 6][h >> 2 & 3] >> 1, decay(t, a - (h & 3)))`],
  ['Swarm', [1, 4, 1], [12, 11, 40], `// Three detuned pulse waves whose width breathes
p = t * a;
w = 32 + (tri(t >> b) >> 1);
((p & 255) < w ? 85 : 0) + ((p + (t * c >> 7) & 255) < w ? 85 : 0) + ((p - (t * c >> 8) & 255) < w ? 85 : 0)`],
  ['Sync', [1, 4, 1], [8, 11, 24], `// A sawtooth restarted by a slower one
(t * a & 255) * (16 + (tri(t >> b) * c >> 4)) >> 4`],
  ['Talker', [1, 8, 1], [6, 13, 31], `// A formant that hops at each step
p = t * a & 255;
s = t >> b;
vca(tri(p * (2 + (s * c ^ s >> 2) % 13)), 255 - p)`],
  ['Euclid', [8, 1, 5], [11, 13, 16], `// b hits spread evenly over c steps, over a low pulse
s = t >> a;
i = s % c;
hit = i * b % c < b ? decay(t, a) : 0;
note = vca(t * pent(i + s / c % 4) >> 3, hit);
low = vca(t * 24 >> 4, decay(t, a + 2));
out(gain(note, 7) + gain(low, 4))`],
  ['Whistlers', [8, 5, 0], [18, 12, 15], `// t squared never stops rising; aliasing folds it back
t * t >> a ^ (t * c & t >> b)`],
  ['Bell', [1, 1, 9], [16, 24, 14], `// Two-operator FM. a = carrier, b = modulator
e = decay(t, c);
vca(tri(t * a + (tri(t * b) * e >> 6)), 64 + (e * 3 >> 2))`],
  ['Surf', [0, 4, 1], [6, 10, 15], `// Noise and a tone trade places
wave = tri(t >> b);
vca(hash(t >> a), wave) + vca(t * c, 255 - wave) - 128`],
  ['Canon', [9, 1, 1], [12, 15, 4], `// A melody against itself, slower and an octave down
s = t >> a;
u = s / (c + 1);
fast = pent((s * b ^ s >> 2) % 10);
slow = pent((u * b ^ u >> 2) % 10);
(t * fast >> 3 & 128) / 2 + (tri(t * slow >> 4) >> 1) + ((t * fast >> 2 & 64) >> 1)`],
  ['Arcade', [1, 9, 1], [8, 13, 24], `// Every step is a falling zap
x = t & (1 << b) - 1;
h = hash(t >> b & 7) & 7;
vca(x * (c + h) * 2 - (x * x >> a + 6) & 128 ? 224 : 32, decay(t, b))`],
  ['Song', [1, 1, 9], [31, 4, 12], `// Drums, bass and lead together
s = t >> c;
x = t & (2 << c) - 1;
kick = vca(tri(2048 * x / (x + 500)), decay(t, c + 1));
snare = (s & 3) == 2 ? vca(hash(t >> 1), decay(t, c)) : 128;
bass = vca(t * pent((s >> 2) * b % 5) >> 4, decay(t, c));
n = pent(5 + (ones(s * a & 63) + (s >> 4)) % 8);
lead = vca(t * n >> 3 & 128 ? 255 : 0, decay(t, c) >> 1);
out(gain(kick, 6) + gain(snare, 5) + gain(bass, 4) + gain(lead, 4))`],
]);

export const GLITCHSTORM = set('GlitchStorm', [
  ['GS 0', [0, 0, 3], [8, 12, 10], '(t & t >> a) + (t | t >> b) & t >> c + 1 | t >> a & t * (t >> b)'],
  ['GS 1', [0, 0, 0], [10, 14, 14], 't >> a + 1 << t % b * t * c'],
  ['GS 2', [0, 4, 5], [12, 20, 12], 't >> c ^ t & 37 | t + (t ^ t >> a) - t * ((t % a ? 2 : 6) & t >> b) ^ t << 1 & (t & b ? t >> 4 : t >> 10)'],
  ['GS 3', [6, 0, 0], [30, 16, 10], 'b * t >> a ^ t & 37 - c | t + (t ^ t >> 11) - t * ((t >> 6 ? 2 : a) & t >> c + b) ^ t << 1 & (t & 6 ? t >> 4 : t >> c)'],
  ['GS 4', [0, 0, 0], [12, 16, 10], 'c * t >> 2 ^ t & 30 - b | t + (t ^ t >> b) - t * ((t >> 6 ? a : c) & t >> a) ^ t << 1 & (t & b ? t >> 4 : t >> c)'],
  ['GS 5', [0, 0, 0], [24, 22, 16], '(t >> a & t) - (t >> a) + (t >> a & t) + t * (t >> c & b)'],
  ['GS 6', [3, 0, 3], [10, 28, 10], 't >> b & t ? t >> a : -t >> c'],
  ['GS 7', [0, 10, 0], [10, 22, 8], `u = t > 65536 ? -65536 : t;
(u >> a | c | u >> (u >> 16)) * b + (u >> b + 1)`],
  ['GS 8', [0, 0, 0], [12, 20, 20], '(t * (t >> a | t >> (a & c)) & b & t >> 8) ^ (t & t >> c | t >> 6)'],
  ['GS 9', [0, 0, 0], [16, 86, 26], '((t >> c) * 7 | (t >> a) * 8 | (t >> b) * 7) & t >> 7'],
  ['GS 10', [0, 0, 0], [8, 22, 16], '(t >> a % (128 - b << (t >> 9 - c))) * b * t >> (c * t << 4) * t >> 18'],
  ['GS 11', [0, 0, 3], [16, 28, 10], '(t * 12 & t >> a | t * b & t >> c | t * b & c / (b << 2)) - 2'],
  ['GS 12', [0, 0, 3], [18, 28, 10], 't * (t >> a) & b * t >> 7 & 8 * t >> c'],
  ['GS 13', [0, 0, 3], [18, 28, 10], 't >> c ^ t & 1 | t + (t ^ t >> 21) - t * ((t >> 4 ? b : a) & t >> 12 - (a >> 1)) ^ t << 1 & (a & 12 ? t >> 4 : t >> 10)'],
  ['GS 14', [0, 0, 3], [8, 12, 10], 't & 4 << a ? t >> b >> c : t >> 4 | (t & c << b ? t << 1 : t)'],
  ['GS 15', [0, 0, 3], [8, 12, 10], 't & 4 << a ? t >> b >> 3 : t >> c | (t & 3 << b ? t << 1 : t)'],
]);
