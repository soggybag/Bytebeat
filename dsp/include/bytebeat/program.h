#pragma once
// Custom equations: 16 small programs made by the equation editor page (web/), loaded from flash by the module
// (drag the page's .uf2 onto it) or from the same .uf2 by VCV Rack.
//
// A program is a list of operations on 64 registers: t, a, b, c, then the constants, then working values. There are
// no jumps, so it always ends, and every program is checked before it can run: a damaged file can't crash the audio.
//
// The image (little endian), at flash offset 1 MB:
//   Header    32 bytes: "BBE1", version, count (16), size of a Program, bytes of source text, CRC-32 of the rest
//   Program   x 16
//   source    the editor's own text (JSON), so the page can open the file again. The module ignores it.
#include <cstddef>
#include <cstdint>

#include "bytebeat/equations.h"

namespace bytebeat {

enum class Op : uint8_t {   // web/compiler.js has the same list, in the same order
    Move, Add, Sub, Mul, Div, Mod, Shl, Shr, And, Or, Xor, Lt, Gt, Le, Ge, Eq, Ne,
    Select,                                                       // dst = dst ? x : y
    Table,                                                        // dst = table y [x], wrapping around its length
    Pent, Tri, Vca, Decay, Hash, Ones, Gain, Out, Min, Max,
    In,                                                           // dst = input y: see Runner::in. Older firmware refuses it
    Count
};

struct Program {
    static constexpr int kRegs = 64, kMaxConst = 32, kMaxOps = 112, kTableBytes = 64;
    char name[16];                       // 0-terminated
    uint8_t lo[3], hi[3];                // knob ranges of a, b, c
    uint8_t numConst, numOps, numTable, result, reserved[2];
    uint32_t constant[kMaxConst];        // registers 4..
    uint32_t op[kMaxOps];                // op | dst << 8 | x << 16 | y << 24
    uint8_t table[kTableBytes];          // each: length, then that many bytes
};
static_assert(sizeof(Program) == 668, "the page writes this layout");

struct CustomSet {
    static constexpr uint32_t kFlashOffset = 1024 * 1024, kMaxBytes = 128 * 1024;
    struct Header {
        char magic[4];
        uint16_t version, count;
        uint32_t programSize, sourceBytes, crc, reserved[3];
    };
    Program program[kNumEquations];
    uint32_t crc = 0;                    // of the loaded image: tells one file from another

    // Copies and checks an image. False (and unusable) if it is missing, damaged or fails a check.
    bool load(const uint8_t* image, size_t size);
    bool loadUf2(const uint8_t* file, size_t size);   // the page's .uf2 (VCV; allocates)
};

bool checkProgram(const Program& p);

// One channel's running program: its registers, with the constants already in place.
struct Runner {
    const Program* p = nullptr;
    uint32_t r[Program::kRegs];
    // What the equation hears from outside, set before run(): the clock count * 256 + how far through the current
    // step (0..255), so clk = in[0] >> 8; and the other channel's last sample.
    static constexpr uint32_t kInputs = 2;
    uint32_t in[kInputs] = {};
    bool usesClk = false;
    void use(const Program* next);
    uint8_t run(uint32_t t, uint32_t a, uint32_t b, uint32_t c);
};

}  // namespace bytebeat
