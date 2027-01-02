# Equation editor page

Write and change the module's equations, hear them, and download a `.uf2` for the module or VCV Rack.
Published at https://soggybag.github.io/Bytebeat/ by `.github/workflows/web.yml`
(needs Settings > Pages > Source: GitHub Actions, once).

    make web-serve     # http://127.0.0.1:8124
    make web-test      # compiler, preview and file against the C++ core

- `compiler.js`: the equation language, the interpreter for the preview, and the `.uf2` file
- `patterns.js`: `tune("c3 e3", t >> 11)` and friends, turned into the operations the module already has (no new
  firmware needed)
- `sets.js`: the two built-in sets as text (the test checks them against `dsp/src`), and "Bytebeat + patterns"
- `share.js`: links with an equation or a set packed in after the `#` (nothing is sent to a server)
- `guide.html`: made from `docs/Writing Equations.md` by `tools/make_guide.mjs`; `guide.js` plays its examples. If you
  change an example there, paste its new link from the editor too (`make web-test` checks they match)
- `functions.html`: the function reference, made the same way from `docs/Functions.md`
- `sound.js`: starts and stops the sound, with what iPhones need. `player.js`: the preview's audio. `app.js`: the page and the library (kept in the browser's local storage)

An equation becomes a short list of operations on 32-bit unsigned numbers (`dsp/include/bytebeat/program.h`), which the
module interprets. There are no jumps and each file is checked when the module starts, so a bad file is ignored.
Operators have C's precedence. A shift of 32 or more gives 0, `x / 0` is all ones and `x % 0` is `x`.

The load shown on the page adds up the cycles of each operation (`CYCLES` in `compiler.js`, counted from the compiled
firmware). The limit is 1150 per channel, out of 3750 per sample for both channels and the effects. It comes from
`make firmware-bench` on the module (2026-12-27): Song, 1118 cycles, on both channels with every effect on averages 97 %
of the time there is. About 1170 would be 100 %.
