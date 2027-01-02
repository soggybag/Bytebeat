# Bytebeat functions

Everything you can call in an equation, with examples to play.

<!--web: Press **Play** on an example and move its knobs. **Open in the editor** lets you change it; your own set isn't touched. New to bytebeat? Start with [the guide](https://soggybag.github.io/Bytebeat/guide.html).-->
Each example has a **Hear it** link, which opens it in the [equation editor](https://soggybag.github.io/Bytebeat/). New to bytebeat? Start with [the guide](https://soggybag.github.io/Bytebeat/guide.html).

These work in the editor, on the Bytebeat module and in its VCV Rack version. They aren't part of standard bytebeat: the guide has [plain versions](https://soggybag.github.io/Bytebeat/guide.html#advanced-sharing-with-other-players) of several, for use in other players.

| Function | Gives you |
|---|---|
| `tri(x)` | A triangle wave |
| `pent(n)` | A note of a pentatonic scale |
| `decay(t, n)` | A level that falls on every note |
| `vca(x, level)` | A sound at that level |
| `gain(x, n)`, `out(sum)` | A mixer |
| `hash(x)` | Noise, or random numbers that repeat |
| `ones(x)` | How many bits are 1 |
| `min(x, y)`, `max(x, y)` | The smaller, the larger |
| `[4, 5, 6][n]` | An item from a list |
| `play("c3 e3", clock)` | Plucked notes |
| `tune("c3 e3", clock)` | Only the pitch of the notes |
| `beat("x..x", clock)` | Only the rhythm |
| `euclid(hits, steps, clock)` | Hits spread evenly |
| `scale("c3 minor", n)` | A note of a scale |
| `clk` | Pulses counted at the CLOCK jack |
| `other` | The other channel's sound |

Three things to know first:

- **A sound** is a number from 0 to 255, and silence is 128. Plain `t * 4` counts as a sound too, because only its lowest 8 bits are heard.
- **A level** is a number from 0 (off) to 255 (full).
- **A clock** is a number that goes up once for each step, such as `t >> 11`. That's four steps a second where these examples start. Use `t >> a` to put the tempo on knob A.

## `tri(x)`: a triangle wave

Turns a sawtooth into a triangle: it climbs from 0 to 255 and comes back down. It's softer than the sawtooth, and the closest thing here to a sine. It repeats every 256 of `x`, so the pitch stays the same: `tri(t * 4)` is the same note as `t * 4`.

```c
tri(t * a)
```

[Hear it: Triangle](https://soggybag.github.io/Bytebeat/#e=eJyLVgopykzMS89JVdJRKinK1ChR0FJI1FTSMdIx0DHQMQRTsQDZCwnf)

Slow it down and it's an LFO. Here it opens and closes the width of a pulse:

```c
(t * 4 & 255) < 20 + (tri(t >> b) >> 1) ? 224 : 32
```

[Hear it: Slow triangle](https://soggybag.github.io/Bytebeat/#e=eJyLVgrOyS9XKCnKTMxLz0lV0lHSKFHQUjBRUFMwMjXVVLBRMDJQ0FbQKCnK1ChRsLNTSNIEkYaaCvYKRkYmClYKxkZKOgY6JjoGOgY6ljoGsQBfnxLR)

Put one inside another for FM: `tri(t * 4 + tri(t * 6))`.

## `pent(n)`: a note that always fits

Gives the multiplier for note `n` of a pentatonic scale, where any two notes sound fine together. Use it as `t * pent(n) >> 3`, where `n` is any number you can work out. There are 15 notes, over three octaves, and then it starts over.

```c
s = t >> 11;
t * pent(s * b) >> 3
```

[Hear it: Pentatonic](https://soggybag.github.io/Bytebeat/#e=eJyLVgpIzStJLMnPy0xW0lEqVrBVKFGws1MwNLSOyStR0FIoSM0r0ShW0FJI0gSJGyvpGOgY6hiASBMdg1gAUPEQew)

`n` has to hold still for the length of a note, so make it from a clock and not from plain `t`.

## `decay(t, n)`: a pluck

A level that starts at 255 and falls to 0, over and over, every 2ⁿ steps of `t`. Use the same `n` as your note clock, so `t >> 11` goes with `decay(t, 11)`. `n` can be from 8 up. It's a level, so it goes into `vca()`.

```c
vca(t * 6, decay(t, a))
```

[Hear it: Decay](https://soggybag.github.io/Bytebeat/#e=eJyLVnJJTU6sVNJRKktO1ChR0FIw01FIAQlplOgoJGpqKulY6hjoGOgYGoOoWABBfgwb)

`255 - decay(t, n)` rises instead, for a swell.

## `vca(x, level)`: turn a sound up and down

Plays sound `x` at a level from 0 to 255. At 0 it's silent, without a click or a hum. This is how you give a note a shape or fade a part in and out.

```c
vca(t * 4, tri(t >> b))
```

[Hear it: Tremolo](https://soggybag.github.io/Bytebeat/#e=eJyLVgopSs3Nz8lX0lEqS07UKFHQUjDRUSgpytQoUbCzU0jS1FTSMdAx0jHQMdAx1zGIBQBdtQyb)

Only the lowest 8 bits of the level count, so 256 is the same as 0. Keep it at 255 or below.

## `gain(x, n)` and `out(sum)`: a mixer

They work as a pair: `out(gain(x, 4) + gain(y, 4))`. `gain` sets how loud each part is, in eighths, and `out` adds them up. If the numbers add up to 8 or less, it can't distort.

```c
x = vca(t * 2, decay(t, 12));
y = tri(t * pent(t >> 11) >> 3);
out(gain(x, 8 - b) + gain(y, b))
```

[Hear it: Mixer](https://soggybag.github.io/Bytebeat/#e=eJwtikEKgzAQRa_yyWqmjmB0I4i5QU_QdhFtkGyiyFiS24tS_uLBe_9lnjGH3YjJGPGbPSkeaAXfMPtCKrAt8_BOBSN0j3feQlJSOAdr-UJ3PdZDafExURb0qDExKtyiCCZmI81_vTSfE--FH-U)

Go over 8 and `out` cuts off the peaks: an overdrive. In this one, B is the drive.

```c
out(gain(tri(t * 4), b))
```

[Hear it: Overdrive](https://soggybag.github.io/Bytebeat/#e=eJyLVvIvSy1KKcosS1XSUcovLdFIT8zM0ygpytQoUdBSMNHUUUjS1FTSMdAx0THQMdAxM9ExiAUAvOEOgg)

## `hash(x)`: noise, and random notes that repeat

Scrambles a number into a random-looking one. The same `x` always gives the same answer.

**From `t`, it's noise.** `hash(t)` is bright, and `hash(t >> 3)` is lower and rougher:

```c
vca(hash(t >> a), decay(t, 11))
```

[Hear it: Noise hit](https://soggybag.github.io/Bytebeat/#e=eJyLVvLLzyxOVcjILFHSUSpLTtTISCzO0ChRsLNTSNTUUUhJTU6s1CjRUTA01NRU0jEAQzMQGQsADVwP1A)

**From a step number, it's a random melody** that you can loop. Here the loop is 8 notes long, and each setting of B gives another tune:

```c
s = t >> 11;
t * pent(hash((s & 7) + b * 8)) >> 3
```

[Hear it: Random tune](https://soggybag.github.io/Bytebeat/#e=eJyLVgpKzEvJz1UoKc1LVdJRKlawVShRsLNTMDS0jskrUdBSKEjNK9HISCzO0NAoVlBTMNdU0FZIUtBSsNDUBKkzVtIxgEIzYx2DWACWghQs)

## `ones(x)`: count the bits

How many of the bits of `x` are 1, so 0 to 32. From a step number it makes a melody that wanders but keeps coming back to itself.

```c
s = t >> 11;
t * pent(ones(s) * b) >> 3
```

[Hear it: Bit melody](https://soggybag.github.io/Bytebeat/#e=eJyLVnLKLFHITc3JT6lU0lEqVrBVKFGws1MwNLSOyStR0FIoSM0r0cjPSy3WKNZU0FJI0gTJGivpGOgY6hjoGOiY6xjEAgCr6xIH)

## `min(x, y)` and `max(x, y)`: limits

The smaller and the larger of two numbers. `min(x, 200)` stops `x` going above 200, and `max(x, 50)` stops it going below 50. On a wave, that flattens the top or the bottom:

```c
min(tri(t * 4), b)
```

[Hear it: Flat top](https://soggybag.github.io/Bytebeat/#e=eJyLVnLLSSxRKMkvUNJRys3M0ygpytQoUdBSMNHUUUjSVNIx0DEz0AFBI1NTHYNYAEv3DCY)

- **Cut to 8 bits first.** `min(t * 4, 200)` soon sticks at 200, because `t * 4` keeps growing. Write `min(t * 4 & 255, 200)`.
- There are no negative numbers here: 3 − 5 is a huge number, and `max` will pick it.

## `[4, 5, 6][n]`: your own list

Gives item `n` of a list, counting from 0, and starts over after the last one. The items are whole numbers from 0 to 255. Use it for a tune in plain multiples of `t`, for levels, or for anything that should change from step to step.

```c
t * [4, 5, 6, 8, 6, 5][t >> a]
```

[Hear it: List](https://soggybag.github.io/Bytebeat/#e=eJyLVvLJLC5R0lEqUdBSiDbRUTDVUTDTUbAAk6ax0SUKdnYKibFKOpY6BjoGOobGICoWAFkSDAs)

## `play("notes", clock)`: notes, ready to hear

Plays notes written as text, one for each step of the clock, and plucks each one.

```c
play("c3 e3 [g3 a3] ~ | c4 g3*2 e3 d3", t >> a)
```

[Hear it: Play](https://soggybag.github.io/Bytebeat/#e=eJyLVgrISaxU0lEqyEms1IhRSjZWSDVWiE43Vkg0jlWoU6hRSDZRSDfWMgIJpxjHKOkolCjY2SkkairpWOoY6BjoGBqDqFgA2iASMg)

| In the text | Means |
|---|---|
| `c3` `f#3` `eb4` | A note, from `c0` to `b8`. Without a number it's in octave 3 |
| `~` or `.` | A rest |
| `[g3 a3]` | Notes that share one step |
| `g3*4` | The same note four times in one step |
| `\|` | A bar line: ignored, it only helps you read |

`c3` is the same pitch as `t * 4`.

## `tune("notes", clock)`: only the pitch

The same text, without the pluck: a steady sawtooth that changes note. Use it wherever you'd write `t * 4`, and then shape it yourself:

```c
n = tune("c3 eb3 g3 [bb3 c4]", t >> 11);
n & t >> b
```

[Hear it: Tune](https://soggybag.github.io/Bytebeat/#e=eJwlxzEOgCAQBMCvbK4wmmxxBBpj5BV2QHOE2F0F_7dwuinyLB9CcdyYy8depUcMi3gjillET60KMZEzQjiu6o7trwmViUrlSW0fKy0Taw)

`tri(tune(...))` gives a softer voice. Its clock can be any number, even `s * b`, unless the text uses `[ ]` or `*`.

## `beat("x..x", clock)`: only the rhythm

A level that jumps up on each hit and falls until the next step. Put it into `vca()` with any sound:

```c
s = t >> a;
vca(hash(t >> b), beat("x..x o.[x x]", s))
```

[Hear it: Beat](https://soggybag.github.io/Bytebeat/#e=eJwdyLEKgCAUBdBfubxJ4SIWNETU0G-owzMEpxqU8PODzniCnEW7UBp2dBwHdIv3e6mp2qr5J1siF-0mynBu4HFhYKQoRLNWuNLTc5q50KcPpt0Vrw)

`x` is a hit, `o` a soft one, and `.` or `~` a rest. `[ ]`, `*` and bar lines work as in `play()`. Notes count as hits too, so one pattern can drive both `tune(p, s)` and `beat(p, s)`:

```c
p = "c2 c2 [c3 eb2] ~";
s = t >> 11;
vca(tri(tune(p, s) * b), beat(p, s))
```

[Hear it: Shared pattern](https://soggybag.github.io/Bytebeat/#e=eJwlyDEOAiEQBdCr_EwF5heAjclm9xKWyxaAk2hDCDtaenYLX_l2uT_L1AdGMdPZhTKwIktLaAl7u0JrOvDNsuR-YoVh2xDjkvunFWfz5ezd1Q3i9LigeqJqsX94YWBkYOCN4fgBBhgekg)

## `euclid(hits, steps, clock)`: even rhythms

Spreads a number of hits as evenly as it can over a number of steps. 3 over 8 is a tresillo, and 5 over 8 a cinquillo. It gives a level, like `beat()`, and the numbers can be knobs:

```c
vca(t * 4, euclid(b, c, t >> 10))
```

[Hear it: Even rhythm](https://soggybag.github.io/Bytebeat/#e=eJyLVnItS81TKMqoLMnIVdJRKktO1ChR0FIw0VFILU3OyUzRSNJRSNZRKFGws1MwNNDUVNIx0DHUMdUx0LHQMTSLBQBenhDC)

Run two with different numbers of steps, and they drift apart and meet again.

## `scale("c3 minor", n)`: notes in a key

Note `n` of a scale, as a sawtooth. Text gives the starting note and the scale, and your maths picks the notes, so whatever it comes up with stays in key. It covers three octaves and then starts over.

```c
s = t >> 11;
n = scale("a2 dorian", (s * b ^ s >> 2) % 12);
vca(n, decay(t, 11))
```

[Hear it: Scale](https://soggybag.github.io/Bytebeat/#e=eJwVyjEKgDAMRuGr_ASEVjI0XUUv4WgVYnUQJIIVwdtLl7d8b6Ix67kTU0GPB8MAkS6ZoUep4hJpxHbdh1oihitosWJBqW_0aCDRd8nerM4Y2571cw9DxHviwMKhVjjMP1DrHA0)

The scales are `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian`, `harmonic`, `pentatonic`, `blues`, `whole` and `chromatic`.

## `clk`: follow the CLOCK jack

Not a function, but a number: the pulses counted at CLOCK. Use it in place of `t >> 11`, and your notes follow the rest of the rack, whatever PITCH does.

```c
play("c3 e3 g3 c4 | b3 g3 e3 d3", clk >> a)
```

[Hear it: On the clock](https://soggybag.github.io/Bytebeat/#e=eJyLVvLPUyjJSFVIzslPzlbSUSrISazUiFFKNlZINVZIN1ZINlGoUUgCM1ONFVKMY5R0FJJzshXs7BQSNZV0DMDQCETGAgA7lRPA)

- `clk >> 1` takes two pulses for each step, and `clk >> 2` takes four.
- RESET starts the count again.
- With nothing patched, it runs from `t`, one step every 2048.

## `other`: hear the other channel

The last sample of the module's other channel, from 0 to 255. Here the other channel plays a plain tone, `t * 6`, and this one turns it down on every step:

```c
vca(other, 255 - beat("x", t >> a))
```

[Hear it: Pumping](https://soggybag.github.io/Bytebeat/#e=eJyLVgoozS3IzEtX0lEqS07UyC_JSC3SUTAyNVXQVUhKTSzRiFGqiFHSUShRsLNTSNTUVNKx1DHQMdAxNAJRsQBjwhDx)

`clk` and `other` need module firmware or a VCV Rack plugin from 28 December 2026 or later: get them from the [latest release](https://github.com/soggybag/Bytebeat/releases/latest). Everything else works with any version that loads your own equations.

## Limits

- An equation can use about 50 operations. The editor shows how much of the limit yours takes.
- All the lists and patterns in one equation share room for about 64 items.
- `play()`, `beat()`, `euclid()`, and anything with `[ ]` or `*`, need a plain clock: `t >> 11`, `t >> a`, `clk` or `clk >> a`.
- A name you've given a value can be used like any number. The functions' own names are taken: `tri = 4` is an error.
