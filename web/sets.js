// Sets to start from. The module's two built-in ones as text (web/test.mjs checks each against the C++ version), and one
// more that mixes in patterns.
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
  ['Chirps', [4,9,1], [12,13,16], `// Each step is a bird call, rising or falling. a = sweep, b = step length, c = loop length
x = t & (1 << b) - 1;
h = hash((t >> b) % c);
d = h >> 4 & 1 ? x : (1 << b) - x;
vca(tri((x * pent(h % 10) >> 2) + (d * d >> a)), decay(t, b))`],
  ['Gamelan', [9,1,1], [13,14,24], `// A melody on FM bells. a = step length, b = melody, c = metal
n = pent((t >> a) * b % 11);
e = decay(t, a);
vca(tri((t * n >> 3) + (tri(t * n * c >> 5) * e >> 6)), e)`],
  ['Arcade', [1,9,0], [8,13,31], `// Zaps, jumps, sirens and coins. a = bend, b = step length, c = which game
x = t & (1 << b) - 1;
h = hash((t >> b & 7) + 8 * c);
n = 2 + (h >> 4 & 15);
g = x * x >> a + 5;
k = h & 3;
p = k == 0 ? x * n * 2 - g : k == 1 ? x * n + g : k == 2 ? x * n + tri(x >> a) * 4 : x * pent((x >> b - 2) * 2 + (h >> 4 & 3)) >> 2;
vca(p & 128 ? 224 : 32, decay(t, b))`],
  ['Drawbars', [9,1,1], [14,31,12], `// An organ: each bit of b is a drawbar. a = step length, c = melody
p = t * pent((t >> a) * c % 11);
m = (b & 1 ? tri(p >> 4) : 128) + (b & 2 ? tri(p >> 3) : 128) + (b & 4 ? tri(p * 3 >> 4) : 128) + (b & 8 ? tri(p >> 2) : 128) + (b & 16 ? tri(p >> 1) : 128);
vca(out((m - 640) * 4), 96 + (decay(t, a) >> 1))`],
  ['Tape chop', [10,0,4], [13,31,12], `// A tune cut up: pieces jump, double and run backwards. a = piece length, b = the cut, c = tone
q = hash((t >> a & 7) + 8 * b);
u = (q & 3) == 0 ? ~t : q & 4 ? t * 2 : t;
u = (u & (1 << a) - 1) + ((q >> 4 & 7) << a);
w = u * pent(u >> a - 1) >> 3;
w ^ (w >> 1 & u >> c)`],
  ['Strum', [10,0,0], [14,31,24], `// Chords, one string at a time. a = length, b = which chords, c = how slow the strum
h = hash((t >> a & 3) + 4 * b);
r = [24, 32, 36, 27, 40, 48, 54, 64][h & 7];
d = c << a - 6;
y = t - d;
z = y - d;
out(gain(vca(t * r >> 3, decay(t, a)), 3) + gain(vca(y * r * 3 >> 4, decay(y, a)), 3) + gain(vca(z * r * (h & 8 ? 5 : 7) >> 4, decay(z, a)), 3))`],
]);

// Spares: four that nearly made it into Originals, the six that Originals 10 to 15 replaced on 2027-01-01, and six of
// Originals to make 16. Only in the editor.
const spares = set('spares', [
  ['Dice kit', [9,0,3], [13,31,16], `// Every step rolls a kick, noise, tone or rest. a = step length, b = the roll, c = loop length
i = (t >> a) % c;
h = hash(i + 32 * b);
k = i ? h & 7 : 0;
x = t & (1 << a) - 1;
w = k < 2 ? tri(2048 * x / (x + 500)) : k < 4 ? hash(t >> (h >> 5 & 3)) : k < 7 ? t * pent(h >> 9 & 7) >> 3 & 128 ? 208 : 48 : 128;
vca(w, decay(t, a - (h >> 3 & 1)))`],
  ['Phase', [9,1,0], [12,15,16], `// One tune played twice, the second faster, so they drift. a = step, b = tune, c = drift
s = t >> a & 7;
u = t * (16 + c) >> 4;
v = u >> a & 7;
n = pent((s * b ^ s >> 1) % 10);
m = pent((v * b ^ v >> 1) % 10);
out(gain(vca(t * n >> 3, decay(t, a)), 3) + gain(vca(t * m >> 2 & 128 ? 255 : 0, decay(u, a)), 3))`],
  ['Song 2', [0,0,9], [31,31,12], `// Drums, bass and lead. a = drums, b = tune, c = tempo
s = t >> c;
i = s & 15;
z = ~t & (1 << c) - 1;
e = z >> c - 8;
j = a & 7 | 2;
k = (i * j & 15) < j;
n = (i & 7) == 4 | i & a >> 3;
drum = k ? tri(z * z >> c - 1) : n ? hash(t) : 128;
bass = t * [24, 32, 36, 27, 24, 36, 32, 30][(s >> 4 & 3) + (b & 4)] >> 4 & 127;
h = hash(i + 16 * b);
lead = h & 3 ? t * pent(h >> 29) >> 2 & 128 : 64;
out(gain(vca(drum, e), 7) + gain(vca(bass + lead, e), 5))`],
  ['Acid', [9,0,1], [12,31,24], `// A squelchy bass line. a = step length, b = the line, c = how far the filter opens
h = hash((t >> a & 15) + 16 * b);
e = decay(t, a);
p = t * pent(h % 8) >> 4 & 255;
h >> 4 & 3 ? vca(vca(tri(p * (16 + (e * c >> 4)) >> 4), 255 - p), 128 + (e >> 1)) : 128`],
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
  ['Old arcade', [1, 9, 1], [8, 13, 24], `// Every step is a falling zap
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
export const EXTRAS = { name: 'Extras', eqs: [...spares.eqs, ...ORIGINALS.eqs.slice(0, 6)] };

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

// Plain oscillator waves, to play the module as a VCO. In all of them a = octaves up, and one cycle is 256 of t, so they
// stay in tune with each other. A cycle has 256 steps at a = 0 and only 8 at a = 5: PITCH goes higher with less grit.
export const WAVEFORMS = set('Waveforms', [
  ['Saw', [0, 0, 0], [5, 4, 12], `// b = level of a second saw, c = how far it is detuned
p = t << a;
out(gain(p, 8 - b) + gain(p + (p * c >> 10), b))`],
  ['Triangle', [0, 0, 0], [5, 16, 4], `// b = folds it over for more overtones, c = an octave below
p = t << a;
k = 8 + b;
out(gain(tri(64 + (tri(p) * k >> 4) - k * 8), 8 - c) + gain(tri(p >> 1), c))`],
  ['Pulse', [0, 1, 0], [5, 14, 12], `// b = width (8 = square), c = the width sways by itself
p = t << a;
w = min(224, b * 16 + (tri(t >> 6) * c >> 4));
(p & 255) < w ? 224 : 32`],
  ['Sine', [0, 0, 0], [5, 4, 4], `// b = an octave up, c = an octave and a fifth up
p = t << a;
x = tri(p);
y = tri(p * 2);
z = tri(p * 3);
x = x * x * (765 - 2 * x) >> 16;
y = y * y * (765 - 2 * y) >> 16;
z = z * z * (765 - 2 * z) >> 16;
out(gain(x, 4) + gain(y, b) + gain(z, c))`],
  ['Morph', [0, 1, 0], [5, 15, 12], `// b = falling saw, triangle, rising saw. c = drives it towards a square
x = t << a & 255;
k = b * 16;
y = x < k ? x * 255 / k : (255 - x) * 255 / (256 - k);
out(gain(y, 8 + c * 4))`],
  ['Sub saw', [0, 0, 0], [5, 3, 3], `// A saw over squares. b = one octave down, c = two
p = t << a;
out(gain(p, 4) + gain(p >> 1 & 128 ? 255 : 0, b) + gain(p >> 2 & 128 ? 255 : 0, c))`],
  ['Supersaw', [0, 1, 0], [5, 16, 2], `// Four saws. b = detune, c = level of the detuned ones
p = t << a;
d = p * b;
out(gain(p, 8 - c * 2) + gain(p + (d >> 10), c) + gain(p - (d >> 11), c) + gain(p - (d >> 10), c))`],
  ['Interval', [0, 0, 0], [5, 7, 8], `// Two saws. b = unison, 2nd, minor 3rd, 3rd, 4th, 5th, 6th, 7th. c = balance
p = t << a;
q = p + (p * [0, 32, 51, 64, 85, 128, 171, 224][b] >> 8);
out(gain(p, 8 - c) + gain(q, c))`],
  ['Chord', [0, 0, 0], [5, 7, 3], `// b = major, minor, sus2, sus4, maj7, min7, dim, power. c = bass
p = t << a;
x = p + (p * [64, 51, 32, 85, 64, 51, 51, 128][b] >> 8);
y = p + (p * [128, 128, 128, 128, 224, 199, 106, 255][b] >> 8);
out(gain(p, 2) + gain(x, 2) + gain(y, 2) + gain(p >> 1 & 128 ? 255 : 0, c))`],
  ['Hard sync', [0, 0, 0], [5, 48, 16], `// A saw restarted by another. b = how much faster it runs, c = a slow sweep
(t << a & 255) * (16 + b + (tri(t >> 7) * c >> 5)) >> 4`],
  ['FM', [0, 0, 1], [5, 24, 8], `// Two sines. b = depth, c = the modulator's pitch: 1, 2, 3 ... times
p = t << a;
x = tri(p * c);
m = x * x * (765 - 2 * x) >> 16;
y = tri(p + (m * b >> 3));
y * y * (765 - 2 * y) >> 16`],
  ['AM', [0, 1, 0], [5, 24, 16], `// A triangle fading another. b = its pitch in eighths (8 = the same), c = depth
p = t << a;
vca(tri(p), 255 - (tri(p * b >> 3) * c >> 4))`],
  ['Formant', [0, 1, 0], [5, 16, 16], `// A vowel-like buzz. b = brightness, c = it opens and closes by itself
p = t << a & 255;
vca(tri(p * (b * 16 + (tri(t >> 7) * c >> 3)) >> 4), 255 - p)`],
  ['Steps', [0, 2, 0], [5, 16, 8], `// A wave in b stairs. c = from saw to triangle
p = t << a;
x = ((p & 255) * b >> 8) * 255 / (b - 1);
y = (tri(p) * b >> 8) * 255 / (b - 1);
out(gain(x, 8 - c) + gain(y, c))`],
  ['Random wave', [0, 0, 1], [5, 63, 4], `// b picks one of 64 waves made of random steps. c = more, shorter steps
p = t << a & 255;
hash((p >> 6 - c) + b * 64)`],
  ['Noise', [0, 4, 0], [5, 13, 8], `// Noise that repeats. b = loop: 5 plays the note, longer is noisier. c = mix in a saw
p = t << a;
out(gain(hash(p >> 3 & (1 << b) - 1), 8 - c) + gain(p, c))`],
]);

// What `other` hears in a preview when nothing else is chosen.
export const DRONE = 't * 6';

// Half bytebeat, half written notes and rhythms (patterns.js), several of them both at once. Only in the editor: the
// module gets it as a custom set.
const pick = (...names) => [...ORIGINALS.eqs, ...spares.eqs].filter((e) => names.includes(e.name));
const mixed = set('mixed', [
  ['First tune', [9, 0, 0], [13, 8, 8], `// Notes as text. a = step length
play("c3 e3 g3 c4 | b3 g3 e3 d3", t >> a)`],
  ['Torn tune', [9, 4, 0], [13, 13, 8], `// The same idea, cut up by bytebeat. b = how fast
s = t >> a;
n = tune("c3 eb3 g3 [bb3 c4]", s);
n & t >> b | n >> 1 & 128`],
  ['Drum kit', [9, 0, 1], [12, 6, 7], `// Kick, snare and hats as text. b = hat level, c = snare sound
s = t >> a;
x = t & (1 << a) - 1;
kick = vca(tri(2048 * x / (x + 500)), beat("x..x..x. x..x.xx.", s));
snare = vca(hash(t >> c >> 1), beat("....x..o", s));
hat = vca(hash(t), beat("x.xx", s));
out(gain(kick, 6) + gain(snare, 4) + gain(hat, b))`],
  ['Dorian', [9, 1, 1], [13, 11, 16], `// Bytebeat picks the notes, a scale keeps them in tune
s = t >> a;
n = scale("a2 dorian", (s * b ^ s >> 2) % c);
vca(tri(n) / 2 + (n >> 1 & 127), decay(t, a))`],
  ['Three hands', [9, 1, 5], [12, 7, 16], `// Three even rhythms of 3, 5 and b hits
s = t >> a;
x = vca(tune("c4", s), euclid(3, 8, s));
y = vca(tri(tune("g3 bb3", s >> 3)), euclid(5, 16, s));
z = vca(tune("c2", s) & 128 ? 255 : 0, euclid(b, c, s));
out(gain(x, 2) + gain(y, 5) + gain(z, 2))`],
  ['Acid', [9, 1, 1], [12, 12, 8], `// b = how far the filter-like sweep opens
s = t >> a;
p = "c2 c2 [c3 eb2] c2 g2 ~ [bb2 c3] f2";
n = tune(p, s) & 255;
e = beat(p, s);
vca(tri(n * (c + (e * b >> 8))), 255 - n * e / 256)`],
  ['Haunted', [10, 5, 6], [13, 12, 14], `// A slow tune against itself through xor
s = t >> a;
n = tune("a2 c3 e3 [d3 c3] g2 b2 d3 ~", s);
n ^ n >> 1 & t >> b ^ n * 2 & t >> c`],
  ['Band', [9, 1, 0], [12, 7, 6], `// A drum, a bass and a bytebeat lead. b = tune, c = lead level
s = t >> a;
x = t & (1 << a) - 1;
kick = vca(tri(2048 * x / (x + 500)), beat("x..x..x.", s));
snare = vca(hash(t), beat("....x..x", s));
bass = play("c2 c2 eb2 g2", s >> 1);
lead = vca(scale("c4 minor", (s * b ^ s >> 3) % 9), decay(t, a));
out(gain(kick, 5) + gain(snare, 3) + gain(bass, 3) + gain(lead, c))`],
]);
export const MIXED = { name: 'Bytebeat + patterns', eqs: [...pick('Plucks', 'Bit count', 'Gray', 'Chords', 'Swarm', 'Talker', 'Whistlers', 'Old arcade'), ...mixed.eqs] };

// clk and other need module firmware and a VCV plugin from 2026-12-28 on.
// Every one follows CLOCK. In all of them a = pulses for each step: 1, 2 or 4. 9 to 15 match the patterns set above.
export const CLOCKED = set('Clocked', [
  ['Clocked tune', [0, 0, 0], [2, 8, 8], `// One note for each pulse at CLOCK. a = slower
play("c3 e3 g3 c4 | b3 g3 e3 d3", clk >> a)`],
  ['Clocked cut', [0, 4, 0], [2, 9, 8], `// The notes follow CLOCK, the texture follows PITCH
tune("c3 eb3 g3 [bb3 c4]", clk >> a) & t >> b`],
  ['Clocked kit', [0, 0, 0], [2, 6, 7], `// Drums on CLOCK. b = hat level, c = bass level
s = clk >> a;
snare = vca(hash(t >> 1), beat("....x..o", s));
hat = vca(hash(t), beat("x.xx", s));
bass = play("c2 c2 [~ c3] eb2", s);
out(gain(snare, 4) + gain(hat, b) + gain(bass, c))`],
  ['Plucks clk', [0, 1, 2], [2, 14, 16], `// Pure bytebeat on CLOCK. b = stride, c = notes in the loop
s = clk >> a;
vca(t * pent(s % c * b) >> 3, beat("x", s))`],
  ['Bit count clk', [0, 1, 5], [2, 7, 12], `// The melody is the number of 1s in the pulse count
w = t * pent(ones(clk >> a) * b) >> 3;
w ^ (w >> 1 & t >> c)`],
  ['Gray clk', [0, 1, 1], [2, 31, 8], `// One bit of the pitch changes at each step
s = clk >> a;
t * (((s ^ s >> 1) & b) + c) & (128 | t >> 6)`],
  ['Canon clk', [0, 1, 1], [2, 15, 4], `// A melody against itself, slower and an octave down
s = clk >> a;
u = s / (c + 1);
fast = pent((s * b ^ s >> 2) % 10);
slow = pent((u * b ^ u >> 2) % 10);
(t * fast >> 3 & 128) / 2 + (tri(t * slow >> 4) >> 1) + ((t * fast >> 2 & 64) >> 1)`],
  ['Euclid clk', [0, 1, 5], [2, 13, 16], `// b hits spread evenly over c steps, over a low pulse
s = clk >> a;
note = vca(t * pent(s % c + s / c % 4) >> 3, euclid(b, c, s));
low = vca(t * 24 >> 4, beat("x", s >> 2));
out(gain(note, 7) + gain(low, 4))`],
  ['Talker clk', [0, 1, 1], [2, 6, 31], `// A formant that hops at each step. b = pitch, c = pattern
p = t * b & 255;
s = clk >> a;
vca(tri(p * (2 + (s * c ^ s >> 2) % 13)), 255 - p)`],
  ['Torn tune clk', [0, 4, 0], [2, 13, 8], `// A tune cut up by bytebeat. b = how fast
n = tune("c3 eb3 g3 [bb3 c4]", clk >> a);
n & t >> b | n >> 1 & 128`],
  ['Drum kit clk', [0, 0, 1], [2, 6, 7], `// Kick, snare and hats as text. b = hat level, c = snare sound
s = clk >> a;
x = 255 - beat("x", s);
kick = vca(tri(t * 2 + 700 * x / (x + 40)), beat("x..x..x. x..x.xx.", s));
snare = vca(hash(t >> c >> 1), beat("....x..o", s));
hat = vca(hash(t), beat("x.xx", s));
out(gain(kick, 6) + gain(snare, 4) + gain(hat, b))`],
  ['Dorian clk', [0, 1, 1], [2, 11, 16], `// Bytebeat picks the notes, a scale keeps them in tune
s = clk >> a;
n = scale("a2 dorian", (s * b ^ s >> 2) % c);
vca(tri(n) / 2 + (n >> 1 & 127), beat("x", s))`],
  ['Three hands clk', [0, 1, 5], [2, 7, 16], `// Three even rhythms of 3, 5 and b hits
s = clk >> a;
x = vca(tune("c4", s), euclid(3, 8, s));
y = vca(tri(tune("g3 bb3", s >> 3)), euclid(5, 16, s));
z = vca(tune("c2", s) & 128 ? 255 : 0, euclid(b, c, s));
out(gain(x, 2) + gain(y, 5) + gain(z, 2))`],
  ['Acid clk', [0, 1, 1], [2, 12, 8], `// b = how far the filter-like sweep opens
s = clk >> a;
p = "c2 c2 [c3 eb2] c2 g2 ~ [bb2 c3] f2";
n = tune(p, s) & 255;
e = beat(p, s);
vca(tri(n * (c + (e * b >> 8))), 255 - n * e / 256)`],
  ['Haunted clk', [0, 5, 6], [2, 12, 14], `// A slow tune against itself through xor
n = tune("a2 c3 e3 [d3 c3] g2 b2 d3 ~", clk >> a);
n ^ n >> 1 & t >> b ^ n * 2 & t >> c`],
  ['Band clk', [0, 1, 0], [2, 7, 6], `// A drum, a bass and a bytebeat lead. b = tune, c = lead level
s = clk >> a;
e = beat("x", s);
x = 255 - e;
kick = vca(tri(t * 2 + 700 * x / (x + 40)), beat("x..x..x.", s));
snare = vca(hash(t), beat("....x..x", s));
bass = play("c2 c2 eb2 g2", s >> 1);
lead = vca(scale("c4 minor", (s * b ^ s >> 3) % 9), e);
out(gain(kick, 5) + gain(snare, 3) + gain(bass, 3) + gain(lead, c))`],
]);

export const LISTENING = set('Other channel', [
  ['Clash', [1, 5, 0], [12, 12, 8], `// This channel against the other one. b = how fast it changes
t * a ^ other & t >> b`],
  ['Duck', [0, 0, 1], [2, 8, 7], `// The other channel, pumping with CLOCK, under a tune. c = its level
s = clk >> a;
out(gain(vca(other, 255 - beat("x", s)), c) + gain(play("c4 g4 eb4 c4 bb3", s), 5))`],
]);
