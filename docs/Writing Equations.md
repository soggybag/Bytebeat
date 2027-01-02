# Writing bytebeat equations

How each piece of maths changes the sound, and how to put the pieces together.

<!--web: Press **Play** on any example to hear it, and move its knobs. **Open in the editor** lets you change the equation itself; your own set isn't touched. Everything here plays at 8192 steps of `t` a second, where the editor starts too, and all the pitches and times below assume that. Turning PITCH moves both together, like tape speed.-->
Every example has a **Hear it** link. It opens the [equation editor](https://soggybag.github.io/Bytebeat/) with that equation in it: press **Play**, then change numbers and listen. Your own set isn't touched. The page starts with PITCH at 8192 steps of `t` a second, and all the pitches and times below assume that. Turning PITCH moves both together, like tape speed.

## The one idea behind it

`t` counts up: 0, 1, 2, 3… The equation turns each `t` into a number, and only the **lowest 8 bits** of the answer are played, as a level from 0 to 255. So 256 is heard as 0, 257 as 1, and so on.

That wrap is the oscillator. Plain `t` climbs from 0 to 255, drops to 0 and climbs again: a sawtooth.

```c
t
```

[Hear it: Saw](https://soggybag.github.io/Bytebeat/#e=eJyLVgpOLFfSUSpR0jEAQwsQjAUAQ10FTA)

At 8192 steps a second it repeats 32 times a second, so it's a 32 Hz sawtooth. Everything else is a way of making it faster, slower, a different shape, or different from one moment to the next.

`t` does two jobs at once:

- its **low bits** change fast enough to hear as pitch
- its **high bits** change slowly enough to hear as rhythm and melody

| Expression | Goes up one every | Use it for |
|---|---|---|
| `t` | step | tone |
| `t >> 8` | 256 steps, 1/32 second | fast flutter |
| `t >> 10` | 1024 steps, 1/8 second | fast notes |
| `t >> 11` | 2048 steps, 1/4 second | notes |
| `t >> 13` | 8192 steps, 1 second | bars, chord changes |

## What each operator does to the sound

### `*` sets the pitch

`t * 2` climbs twice as fast, so it's an octave higher. Each extra 1 adds another 32 Hz, which gives you the harmonic series:

| | `t` | `t*2` | `t*3` | `t*4` | `t*5` | `t*6` | `t*8` |
|---|---|---|---|---|---|---|---|
| Pitch | 32 Hz | 64 Hz | 96 Hz | 128 Hz | 160 Hz | 192 Hz | 256 Hz |
| Above `t` | – | octave | octave + fifth | 2 octaves | 2 octaves + major third | 2 octaves + fifth | 3 octaves |

For notes in between, multiply and then shift: `t * 3 >> 1` is 1.5 times the pitch, a fifth up. Only whole numbers work, so write that instead of `t * 1.5`.

Multiply **before** you shift. `(t >> 1) * 3` is the same note, but it moves in bigger jumps, so it's rougher.

```c
t * [4, 6, 8, 6][t >> 11]
```

[Hear it: Fifths](https://soggybag.github.io/Bytebeat/#e=eJyLVnLLTCvJKFbSUSpR0FKINtFRMNNRsNBRMIuNLlGws1MwNIxV0jEAQwsQjAUAPxQLrQ)

### `>>` slows things down

Each shift to the right halves the speed. On a tone, `t >> 1` is an octave lower. Shift far enough and it stops being a tone and becomes a clock.

`<<` is the opposite: `t << 1` is the same as `t * 2`.

### `&` cuts holes

`&` keeps only the bits that are 1 on **both** sides. The result is never bigger than either side, so it usually gets thinner or quieter.

**With a fixed number, it changes the shape of the wave:**

- `t & 128` keeps one bit: a square wave at the same pitch.
- `t & 64` is a square an octave higher, at half that level.
- `t & 240` drops the lowest four bits: the same note in 16 coarse steps, which is bitcrushing.

```c
t * 4 & 128
```

[Hear it: Square](https://soggybag.github.io/Bytebeat/#e=eJyLVgouLE0sSlXSUSpR0FIwUVBTMDSyUNIxAEMLEIwFAKc7CDE)

**With a slow count, it makes rhythm.** The slow side switches the bits of the tone on and off in a pattern. This is the classic bytebeat sound:

```c
t * 4 & t >> b
```

[Hear it: Classic](https://soggybag.github.io/Bytebeat/#e=eJyLVnLOSSwuzkxW0lEqUdBSMFFQUyhRsLNTSFLSMdAx0jHQsdAxNNKxiAUA3bQJpg)

Turn **B** to change the speed. At its lowest it's a buzz, and further up it becomes a rhythm.

### `|` fills in

`|` keeps bits that are 1 on **either** side. The result is never smaller than either side. As a slow count fills up with 1s, the tone has less room to move, so the sound thins to nothing, then jumps back to full. That makes a natural swell and cut.

```c
t * 4 | t >> b
```

[Hear it: Fill](https://soggybag.github.io/Bytebeat/#e=eJyLVnLLzMlR0lEqUdBSMFGoUShRsLNTSFLSMdAx0THQsdAxNNKxiAUAtaUIww)

### `^` clashes

`^` (exclusive or) keeps bits that **differ**. Between two tones it behaves much like a ring modulator. For `t * 4 ^ t * 5` (128 Hz and 160 Hz), the strongest parts are at 32 Hz and 288 Hz: the difference and the sum. The two original notes all but disappear.

```c
t * 4 ^ t * 5
```

[Hear it: Clash](https://soggybag.github.io/Bytebeat/#e=eJyLVnLOSSzOUNJRKlHQUjBRiFMA0aZKOgZgaAGCsQCrcAhb)

With a slow count it flips the tone's bits in changing patterns but, unlike `&`, it never goes quiet. Use it for constant movement.

```c
t * 4 ^ t * 4 >> 1 & t >> b
```

[Hear it: Morph](https://soggybag.github.io/Bytebeat/#e=eJyLVvLNLyrIUNJRKlHQUjBRiFOA0HZ2CoYKagolIEaSko6BjomOgY6FjqGxjkUsAEbhC4o)

### `+` moves, and only mixes if you make room

Adding a fixed number to a tone changes nothing you can hear: it only starts the wave at a different point.

**Adding two tones directly doesn't mix them.** `t * 4 + t * 5` is just `t * 9`: one sawtooth at a new pitch. To mix, cut each one to 8 bits and turn it down first, so the total still fits under 256:

```c
(t * 4 & 255) / 2 + (t * 5 & 255) / 2
```

[Hear it: Mixed](https://soggybag.github.io/Bytebeat/#e=eJyLVvLNrEhNUdJR0ihR0FIwUVBTMDI11VTQVzBS0FYAi5kiiSnpGIChBQjGAgCQEAwc)

For more than two parts, the mixer does this for you: `out(gain(x, 4) + gain(y, 4))`. The numbers are eighths. If they add up to 8 or less, it can't clip.

Adding something that **moves** pushes the tone back and forth in time. A slow wobble bends the pitch, and a fast one adds metallic overtones (this is FM):

```c
t * 8 + tri(t >> 3) / 2
```

[Hear it: Warble](https://soggybag.github.io/Bytebeat/#e=eJyLVgpPLErKSVXSUSpR0FKwUNBWKCnK1ChRsLNTMNZU0FcwUtIxAEMLEIwFACtUCy8)

```c
tri(t * 4 + tri(t * a) * b / 16)
```

[Hear it: Metal](https://soggybag.github.io/Bytebeat/#e=eJyLVvJNLUnMUdJRKinK1ChR0FIwUdBWgLETNRW0FJIU9BUMzTSVdAx1DHUMdAzNdIyNdCxiAbjtDZw)

### `%` makes odd lengths

`x % n` counts from 0 to n − 1 and starts over. Masks and shifts only give you 2, 4, 8, 16. `%` gives you 3, 5, 7 and everything else.

- **On the melody count:** `(t >> 11) % 3` is a three-note loop. Run it against a pattern of 4 and they take 12 notes to line up again.
- **On `t` itself:** `t % 200` is a higher, quieter sawtooth than `t`, because it turns over before it reaches 255.

```c
s = t >> 10;
t * ([4, 5, 6][s] + [0, 0, 4, 0][s])
```

[Hear it: Three vs four](https://soggybag.github.io/Bytebeat/#e=eJwdyDsKgDAQBcCrPLby84oVoghiTmG3poxYKSTR80tkujHZzhQj3ozjfpJQMlYUeI9Bl_0q6NCYI0ZiCpYDepgSSjhC67RC_c1V-ACQwhRP)

A list starts over after its last item, so `[4, 5, 6][s]` is a three-note loop without writing `% 3`.

### `/` slows by any amount

`x / 2` is the same as `x >> 1`, but `/` also does 3, 5 or 100. `t / 3000` is a clock that ticks every 3000 steps, for tempos the shifts can't reach.

### Comparing makes pulses and choices

`x ? y : z` plays `y` while `x` is true, otherwise `z`. Compared with a tone, it makes a pulse wave, and moving the threshold changes its width:

```c
(t * 4 & 255) < 20 + (tri(t >> 6) >> 1) ? 255 : 0
```

[Hear it: Pulse](https://soggybag.github.io/Bytebeat/#e=eJyLVgoozSlOVdJR0ihR0FIwUVBTMDI11VSwUTAyUNBW0CgpytQoUbCzUzDTBJGGmgr2IAUKVgoGSjoGYGgBgrEAW7cPbQ)

### `t * t` never settles

The bigger `t` gets, the faster `t * t` climbs, so the pitch keeps rising until it folds back down as aliasing. The shift sets how fast that happens.

```c
t * t >> a
```

[Hear it: Whistle](https://soggybag.github.io/Bytebeat/#e=eJyLVgrPyCwuyUlV0lEqUdBSKFGws1NIVNKx0DHQMdAxtNCx0LGIBQDBhQk1)

## The built-in helpers

These are our own additions, not standard bytebeat. The [function reference](https://soggybag.github.io/Bytebeat/functions.html) has an example to play for each one. [Advanced: sharing with other players](#advanced-sharing-with-other-players) has a plain version of most of them.

| Write | Get |
|---|---|
| `tri(x)` | A triangle: softer than the sawtooth, closer to a sine |
| `pent(n)` | Note `n` of a pentatonic scale, 15 notes over three octaves. Play it with `t * pent(n) >> 3`. Any two notes sound fine together |
| `[4, 5, 6][n]` | Item `n` from your own list, starting over at the end |
| `decay(t, n)` | Falls from 255 to 0 every 2ⁿ steps (n from 8 up). Use the same `n` as your note clock |
| `vca(x, level)` | Sound `x` at a level from 0 to 255 |
| `hash(t)` | Noise. `hash(t >> 3)` is lower and rougher |
| `hash(n)` | A random-looking number that is always the same for the same `n`: a repeatable random melody |
| `ones(n)` | How many bits of `n` are 1: a melody that repeats inside itself |
| `gain(x, n)`, `out(sum)` | The mixer |

## Notes and rhythms as text

You can also write tunes and drum patterns out as text, and use them anywhere in an equation. They're ordinary parts, like `tri()` or `t >> 8`, so you can cut them up with `&` and `^`, or have bytebeat choose the notes. Each equation still has its own place on the ALGO knob, whichever way it's written.

```c
play("c3 e3 g3 c4 | b3 g3 e3 d3", t >> a)
```

[Hear it: Tune](https://soggybag.github.io/Bytebeat/#e=eJyLVgopzUtV0lEqyEms1IhRSjZWSDVWSDdWSDZRqFFIAjNTjRVSjGOUdBRKFOzsFBI1lXQsdQx0DHQMjXUsdCxiAWKFEJc)

The text is the pattern. The second part is its clock, one step of the pattern for each count, so A sets the tempo here.

| In a pattern | Means |
|---|---|
| `c3` `f#3` `eb4` | A note. Without a number it's in octave 3 |
| `x` | A hit |
| `o` | A soft hit |
| `.` or `~` | A rest |
| `[g3 a3]` | Notes that share one step |
| `g3*4` | The same note four times in one step |
| `"x..x \| x.x."` | A bar line: ignored, it only helps you read |

There are five functions:

| Write | Get |
|---|---|
| `play("c3 e3", t >> 11)` | Plucked notes, ready to hear |
| `tune("c3 e3", t >> 11)` | Only the pitch: a sawtooth, to use where you would write `t * 4` |
| `beat("x..x", t >> 11)` | Only the rhythm: a level that falls after each hit, to use in `vca()` |
| `euclid(3, 8, t >> 11)` | A rhythm of 3 hits spread evenly over 8 steps. These can be knobs |
| `scale("c3 minor", n)` | Note `n` of a scale, over three octaves |

`c3` is the same pitch as `t * 4`, so tunes agree with plain multiples of `t`. The scales are major, minor, dorian, phrygian, lydian, mixolydian, harmonic, pentatonic, blues, whole and chromatic.

**Cut a tune up with bytebeat.** Use `tune()` in place of `t * 4`, and everything you know about `&`, `|` and `^` still works:

```c
s = t >> a;
tune("c3 eb3 g3 [bb3 c4]", s) & t >> b
```

[Hear it: Torn](https://soggybag.github.io/Bytebeat/#e=eJyLVgrJL8pT0lEqVrBVKFGws1NItI7JKynNS9WIUUo2VkhNMlZIN1aITkoyVkg2iY1R0lEo1lRQgyhNUtKx1DHRMdAxNAIhi1gATFcT6Q)

**Let bytebeat write the tune.** The maths picks a number and the scale turns it into a note that fits:

```c
s = t >> a;
n = scale("a2 dorian", (s * b ^ s >> 2) % c);
vca(n, decay(t, a))
```

[Hear it: Dorian](https://soggybag.github.io/Bytebeat/#e=eJwdykEKgzAQBdCrfAaEpPzNZCEU0ZW3MApjdFEoU2ik0NuLvvWbZPx8X-ZCqehxYBhgXXZHj1rsvYcslrDdKQsRKh5YsaBeNUU0KLHL_isWnNj2Yv9wEBaj8ElloiaqUtv5BIq_HPU)

**Play knobs as rhythm.** B is the number of hits and C the number of steps:

```c
s = t >> a;
vca(tune("c3 c3 eb3 g3", s >> 3), euclid(b, c, s))
```

[Hear it: Euclid](https://soggybag.github.io/Bytebeat/#e=eJwdy8EKQEAUBdBfub3VTN3NeCGJna8wFjyTlGwG3y_254wy3Hbsq1AyOlzoe8xtPB-b3XWfyUUxhSnSotg0CpE_o55I_3QLYUT2XtgwsGQoWDNU0wuwOBg2)

**Make a drum part.** Noise is a snare or a hat, depending on the pattern and level:

```c
s = t >> a;
snare = vca(hash(t >> 1), beat("....x..o", s));
hat = vca(hash(t), beat("x.xx", s));
bass = play("c2 c2 [~ c3] eb2", s);
out(gain(snare, 3) + gain(hat, 1) + gain(bass, 4))
```

[Hear it: Drums](https://soggybag.github.io/Bytebeat/#e=eJxVjsEKgzAQRH9lyCmhS9DYg0X01L8wHlaRptDGYmJJL_32ooVKjzPzZndacZ6XexAkAmpENA24sj54nkfUeA4sHQcntyRXhH7kKK3QWuuk9WQFIShVWe84_hV2NumUdq7nsL563PglrRgMBoP2jaHoMPbmy1XWT0uUF756uU0hFAoHbIbjSMh_cr1HOCol6EQZZZQbKqnsPjzwPkA)

- Give a pattern a name to use it twice: `p = "c3 e3 g3";` and then `tune(p, s)` and `beat(p, s)`.
- `beat()`, `play()`, `euclid()` and anything with `[ ]` or `*` need a plain clock, written as `t >> 11`, `t >> a` or `clk`. `tune()` without those takes any number, even `s * b`.
- There's room for about 64 items in all the lists and patterns of one equation. Short loops of different lengths sound longer than they are.
- For a whole set of these, choose **Start again from**, then **Bytebeat + patterns**. Slots 0 to 7 are pure bytebeat, and 8 to 15 use patterns.

## Listening to the rack

Two more names bring in what's happening outside the equation. They need module firmware or a VCV Rack plugin from 28 December 2026 or later: get them from the [latest release](https://github.com/soggybag/Bytebeat/releases/latest).

### `clk` follows the CLOCK jack

`clk` goes up by one for each pulse at CLOCK. Use it in place of `t >> 11`, and the notes follow your sequencer or drum machine:

```c
play("c3 e3 g3 c4 | b3 g3 e3 d3", clk >> a)
```

[Hear it: Clocked tune](https://soggybag.github.io/Bytebeat/#e=eJyLVnLOyU_OTk1RKCnNS1XSUSrISazUiFFKNlZINVZIN1ZINlGoUUgCM1ONFVKMY5R0FJJzshXs7BQSNZV0DMDQSMdCxyIWAE9xFBc)

- **The tempo comes from CLOCK and the pitch from PITCH**, so you can change one without the other.
- `clk >> 1` takes two pulses for each step, `clk >> 2` takes four. For two notes in one pulse, use `[c3 e3]`.
- **RESET** starts the count again. The next pulse, or one that arrives with it, is step 0.
- When the clock stops, the count waits and the last note fades out.
- With nothing patched, `clk` runs from `t`, one step every 2048, so the equation still plays. The first pulse takes over, until the module is switched off.

Mix the two kinds of time for sounds that lock to the beat but still have bytebeat's texture:

```c
tune("c3 eb3 g3 [bb3 c4]", clk >> a) & t >> b
```

[Hear it: Clocked cut](https://soggybag.github.io/Bytebeat/#e=eJyLVnLOyU_OTk1RSC4tUdJRKinNS9WIUUo2VkhNMlZIN1aITkoyVkg2iY1R0lFIzslWsLNTSNRUUFMoAbGSlHQMdEx0DHSMdAyNdCxiAXx-FIs)

For a whole set to play with, choose **Start again from**, then **Clocked**. All 16 equations follow CLOCK: some are bytebeat, some use patterns and some are both. A sets how many pulses each step takes: 1, 2 or 4.

### `other` hears the other channel

`other` is the last sample from the other channel, 0 to 255, before any effects. In the examples here, the other channel plays a plain tone, `t * 6`.

```c
t * a ^ other & t >> b
```

[Hear it: Other clash](https://soggybag.github.io/Bytebeat/#e=eJyLVvIvyUgtUkjOSSzOUNJRKlHQUkhUiFPIB4uqKZQo2NkpJCnpGOqY6hjoGBqBkEUsAK0mDi0)

Turn the other channel down on every pulse, so that it pumps:

```c
vca(other, 255 - beat("x", clk >> a))
```

[Hear it: Pump](https://soggybag.github.io/Bytebeat/#e=eJyLVgoozS1Q0lEqS07UyC_JSC3SUTAyNVXQVUhKTSzRiFGqiFHSUUjOyVaws1NI1NRU0jEAQyMdCx2LWAAu1BBP)

- For the most to play with, put an equation that uses `other` on one channel and a different one on the other: press **LINK** for free mode, or use the Neighbour SPREAD mode.
- If both channels use `other`, each hears the other and they feed back.
- The editor lets you choose what the other channel plays, and has a CLOCK slider, when an equation uses them.

## Build one, step by step

**1. A melody.** `s` counts the notes, four a second. `s * b` jumps through the scale, so B changes the tune.

```c
s = t >> 11;
t * pent(s * b) >> 3
```

[Hear it: 1 Melody](https://soggybag.github.io/Bytebeat/#e=eJyLVjJU8E3NyU-pVNJRKlawVShRsLNTMDS0jskrUdBSKEjNK9EoVtBSSNIEiRsr6RjoGOoY6FjomOtYxAIA71EPAw)

**2. Give the notes a shape.** `decay` uses the same 11 as the clock, so every note starts loud and dies away.

```c
s = t >> 11;
vca(t * pent(s * b) >> 3, decay(t, 11))
```

[Hear it: 2 Plucked](https://soggybag.github.io/Bytebeat/#e=eJwVybEOQDAUBdBfuenUNnfwGDQRvsGOodpORCQeib8XZz2TqTHud9pKNjQXeiiGASLdfDwpWoXHWQ61FzxW919D5JLia5UQcc6worBiYMuwfIL7FLI)

**3. Make it wander.** Mixing in a slower count changes the pattern every four notes. `% 8` keeps it in the lower half of the scale.

```c
s = t >> 11;
n = (s * b ^ s >> 2) % 8;
vca(t * pent(n) >> 3, decay(t, 11))
```

[Hear it: 3 Wander](https://soggybag.github.io/Bytebeat/#e=eJwVyTEKgDAQBMCvLAEhkS08LQyIfsPCKERNe4gJgr8X25nFdJijnuk2NBkjCqYJIkNQxQibUWPHhvxz61DBD0GfI9qCGlfSYtX91xFnOuJrCyHinGFDYUPPnn79AFg7GZc)

**4. Add a bass and mix.** The bass moves once every eight notes. `& 128 ? 255 : 0` turns it into a square wave.

```c
s = t >> 11;
n = (s * b ^ s >> 2) % 8;
lead = vca(t * pent(n) >> 3, decay(t, 11));
bass = t * [4, 4, 5, 6][s >> 3] >> 1 & 128 ? 255 : 0;
out(gain(lead, 6) + gain(bass, 2))
```

[Hear it: 4 Bass](https://soggybag.github.io/Bytebeat/#e=eJwljdsKgkAYBl9lEIpd-y9cT0miQa-hBuuBCGILdgt6-9Auv-FjpotyLtb7SCJPQ6BtMabunaNBeWJGrvgVp5odVd27x2JnGj6TVYGY1-KCcnq9ZMK8TPargmCM1nXvRuv_4pguF3KhEMqh25TZsPXYY9KKM2lRcCKpe_d8B3Wzd6fWmFBqDmx79Qmp1pEkYiSRSo5SDT_jYDJQ)

**5. Add a drum.** A burst of noise on every second note.

```c
s = t >> 11;
n = (s * b ^ s >> 2) % 8;
lead = vca(t * pent(n) >> 3, decay(t, 11));
bass = t * [4, 4, 5, 6][s >> 3] >> 1 & 128 ? 255 : 0;
snare = s & 1 ? vca(hash(t), decay(t, 11)) : 128;
out(gain(lead, 4) + gain(bass, 2) + gain(snare, 2))
```

[Hear it: 5 Beat](https://soggybag.github.io/Bytebeat/#e=eJxdjtFKxDAURH_lUFCSeh-abqtlQ3fB32gqZHeLK8hVTBT8e0n0yceZO3fmLM3I4xZzI01iJnM44JwPqsyYRMuJJ1Kxe8sNkw_6usULM1_naDIt75tmo7ZEdsJlO8dvkwXnrPVBTzH9FrcsgzAIo3C_LrVyt9Y9bnH9xJF-HNnT-aBJ48fGTCo3jnXsGtPVZPtvg3159kHfPrN5ji9qCp8wWO6ouiBIwf_TtbsYtpFOnHQyyYNM6w_sm0Um)

The `128` is silence. In the mixer, 128 is the middle of the wave, not 0.

## Choosing what the knobs do

`a`, `b` and `c` are whole numbers. The editor's **Knob ranges** set what each one gives at its left and right ends.

| Put a knob on | It feels like | Good range |
|---|---|---|
| a shift that makes a clock, `t >> a` | tempo, in doublings | 8 to 13 |
| a shift beside `&`, `^` or "or" | texture turning into rhythm | 4 to 12 |
| a multiplier, `t * a` | pitch, in harmonics | 1 to 16 |
| a melody number, `s * b` | a different tune | 1 to 7 |
| a loop length, `s % c` | pattern length | 3 to 16 |

- Small ranges are easier to play. Every step should do something you can hear.
- Aim for one knob each for time, notes and texture.
- A multiplier knob clicks as it turns, because `t` is already large and the wave jumps to a new place. For smooth pitch changes, use the module's PITCH.

## Traps

**Order of operations.** Without brackets, these are worked out first to last:

1. `*` `/` `%`
2. `+` `-`
3. `<<` `>>`
4. `<` `>` `<=` `>=`
5. `==` `!=`
6. `&`
7. `^`
8. `|`

- `t >> 4 + b` means `t >> (4 + b)`
- `t & 128 == 0` means `t & (128 == 0)`, which is always 0. Write `(t & 128) == 0`

**No negative numbers.** 3 − 5 wraps round to a huge number. As sound that's fine, because the low 8 bits still work. It goes wrong when you compare, divide or shift the result.

**A melody inside a multiplication only works if it holds still.** `t * pent(s)` is fine, because `s` stays the same for a whole note. `t * tri(t >> 6)` isn't vibrato: `t` gets so large that each small change throws the wave somewhere new. **Add** the movement instead, as in Warble above.

## If it sounds wrong

| You hear | Likely cause | Try |
|---|---|---|
| Silence | The answer is stuck on one number, often because `&` found no bits in common | Remove parts until it plays, then put them back one at a time |
| One long buzz, no rhythm | Nothing slow in it | Add `& t >> 8`, or a melody from `t >> 11` |
| Clicks with no pitch | Shifted too far | Use a smaller shift, or multiply `t` |
| Harsh noise when you add parts | The total goes over 255 and wraps | Use `out(gain(…) + …)` |
| A click at the start of each note | The level jumps. Some is natural in a pluck | Use `tri()` for a softer wave, or the module's filter |
| Good, but too shrill | Strong overtones, or notes too high | Lower the multiplier, use `tri()`, or use the module's filter |
| "Too much work for the module" | Over the limit, which is roughly 50 operations | Drop a voice, or replace `%` and lists with something simpler |

## On the module

- Linked, both channels run the same equation (except in the Neighbour mode), and **SPREAD** shifts one against the other. So even a simple equation turns stereo.
- The Cross-mod effect does `^`, `&` and `|` between the two **channels**, so you can try those combinations without writing anything.
- **RESET** sets `t` back to 0, so patterns start again from the top. A trigger every bar keeps an equation in time with the rest of the rack.
- PITCH changes the tempo as well as the pitch, because both come from `t`.

## Ones to take apart

These are in the Originals set. In the editor, choose **Start again from**, then **Originals**. That replaces the set you're working on, so save it first.

| Equation | Look for |
|---|---|
| **Plucks** | The shortest complete tune: clock, scale, decay |
| **Bit count** | `ones()` as a composer |
| **Swarm** | Slightly detuned copies for thickness |
| **Euclid** | Rhythms from `%` |
| **Gamelan** | FM: a triangle inside a triangle |
| **Drums** | Kick, hats and bass in one equation |

**Extras** has ten more that aren't built into the module. **Song 2** is there: drums, bass and lead in one equation, right at the limit of what fits.

## Playing it as a VCO

Choose **Start again from**, then **Waveforms (VCO)** for 16 plain oscillator waves: saw, triangle, pulse, sine, detuned saws, intervals, chords, hard sync, FM and more. Patch a keyboard or sequencer into PITCH, which follows 1 V/oct.

- **A** is the octave in all of them. B and C change the sound, such as the pulse width or the detune.
- **Tune it** with the PITCH knob and a tuner. There's no marked C.
- **For high notes, turn PITCH up before A.** Each step of A plays the wave in half as many steps, so it gets grittier. PITCH doesn't, but with A at 0 it stops at 750 Hz, about F#5. Above that, raise A.
- **Two voices:** in free mode, each channel has its own wave, octave and tuning.

## Advanced: sharing with other players

Classic bytebeat is only `t`, numbers and the operators of the C language. The helpers were made for this module. They're easier to read, and each one costs the module a single step, where the long version takes several. But they only work in this editor, on the module and in its VCV Rack version.

To use one of your equations in another bytebeat player, swap each helper for its plain version:

| Helper | Plain version |
|---|---|
| `tri(x)` | `(x & 255) < 128 ? (x & 255) * 2 : 511 - (x & 255) * 2` |
| `pent(n)` | `[24, 27, 30, 36, 40, 48, 54, 60, 72, 80, 96, 108, 120, 144, 160][n % 15]` |
| `decay(t, n)` | `255 - (t >> n - 8 & 255)` |
| `vca(x, level)` | `((x & 255) - 128) * level / 256 + 128` |
| `gain(x, n)` | `((x & 255) - 128) * n` |
| `out(sum)` | `min(255, max(0, 128 + sum / 8))` |

- Put brackets around each one when you swap it in, and around whatever you put in place of `x`, `n` or `level`.
- The plain `vca`, `gain` and `out` need negative numbers, which equations here don't have. They're for other players only.
- Patterns (`play`, `tune`, `beat`, `euclid` and `scale`), `clk` and `other` only work here.
- `hash` and `ones` have no short plain version. For noise, many players have `random()`: try `random() * 255` in place of `hash(t)`.
- Lists start over by themselves here. Elsewhere, write the length: `[4, 5, 6][s % 3]`.
- `name = value;` steps need commas in some players: `s = t >> 11, t * pent(s)`.

**The other way round,** most classic one-liners paste straight in. Decimals and functions such as `sin()` don't work here: use `tri()` for a smooth wave, and `t * 3 >> 1` for `t * 1.5`.
