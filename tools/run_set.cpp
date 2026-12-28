// For web/test.mjs. `run_set builtin`: samples of both built-in sets. `run_set IMAGE`: the same settings through a
// custom image or .uf2 from the page. Prints one checksum per equation; exit 1 if the image is refused.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "bytebeat/program.h"

using namespace bytebeat;

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const bool builtin = !std::strcmp(argv[1], "builtin");
    static CustomSet set;
    if (!builtin) {
        std::ifstream f(argv[1], std::ios::binary);
        const std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
        const bool uf2 = d.size() > 4 && !std::memcmp(d.data(), "UF2\n", 4);
        if (!(uf2 ? set.loadUf2(d.data(), d.size()) : set.load(d.data(), d.size()))) return std::puts("refused"), 1;
    }
    for (int e = 0; e < (builtin ? 32 : 16); e++) {
        const Equation* q = builtin ? (e < 16 ? &kOriginals[e] : &kEquations[e - 16]) : nullptr;
        const Program& p = set.program[e & 15];
        const uint32_t lo[3] = {q ? q->aMin : p.lo[0], q ? q->bMin : p.lo[1], q ? q->cMin : p.lo[2]};
        const uint32_t hi[3] = {q ? q->aMax : p.hi[0], q ? q->bMax : p.hi[1], q ? q->cMax : p.hi[2]};
        Runner r;
        r.use(q ? nullptr : &p);
        uint32_t h = 2166136261u, n = 0;
        for (uint32_t a = lo[0]; a <= hi[0]; a++)
            for (uint32_t b = lo[1]; b <= hi[1]; b += 1 + (hi[1] - lo[1]) / 12)
                for (uint32_t c = lo[2]; c <= hi[2]; c++)
                    for (uint32_t k = 0; k < 100; k++) {
                        const uint32_t t = k < 90 ? k * 7919u + n++ % 977 : 0xFFFFFFF0u + k;
                        r.in[0] = t * 37u, r.in[1] = (t >> 5) & 255u;
                        h = (h ^ (q ? q->fn(t, a, b, c) : r.run(t, a, b, c))) * 16777619u;
                    }
        std::printf("%08x\n", h);
    }
}
