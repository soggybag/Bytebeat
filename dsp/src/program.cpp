#include "bytebeat/program.h"

#include <cstring>
#include <vector>

#include "bytebeat/ops.h"

namespace bytebeat {

bool checkProgram(const Program& p) {
    if (std::memchr(p.name, 0, sizeof p.name) == nullptr) return false;
    if (p.numConst > Program::kMaxConst || p.numOps > Program::kMaxOps || p.numTable > Program::kTableBytes) return false;
    for (int k = 0; k < 3; k++)
        if (p.lo[k] > p.hi[k]) return false;
    const int firstFree = 4 + p.numConst;
    uint64_t written = (uint64_t(1) << firstFree) - 1;   // registers that hold something
    auto readable = [&](uint32_t r) { return r < Program::kRegs && ((written >> r) & 1); };
    for (int i = 0; i < p.numOps; i++) {
        const uint32_t w = p.op[i], op = w & 255, d = (w >> 8) & 255, x = (w >> 16) & 255, y = w >> 24;
        if (op >= (uint32_t)Op::Count || d < (uint32_t)firstFree || d >= Program::kRegs || !readable(x)) return false;
        if (op == (uint32_t)Op::Table) {
            if (y >= p.numTable || p.table[y] == 0 || y + 1u + p.table[y] > p.numTable) return false;
        } else if (op == (uint32_t)Op::In) {
            if (y >= Runner::kInputs) return false;
        } else if (!readable(y)) {
            return false;
        }
        if (op == (uint32_t)Op::Select && !readable(d)) return false;
        written |= uint64_t(1) << d;
    }
    return readable(p.result);
}

bool CustomSet::load(const uint8_t* image, size_t size) {
    Header h;
    if (size < sizeof h) return false;
    std::memcpy(&h, image, sizeof h);
    if (std::memcmp(h.magic, "BBE1", 4) != 0 || h.version != 1 || h.count != kNumEquations ||
        h.programSize != sizeof(Program) || h.sourceBytes > kMaxBytes)
        return false;
    const size_t body = sizeof program + h.sourceBytes;
    if (sizeof h + body > size || sizeof h + body > kMaxBytes) return false;
    uint32_t sum = 0xFFFFFFFFu;
    for (size_t i = 0; i < body; i++) {
        sum ^= image[sizeof h + i];
        for (int k = 0; k < 8; k++) sum = (sum >> 1) ^ (0xEDB88320u & (0u - (sum & 1)));
    }
    if (~sum != h.crc) return false;
    std::memcpy(program, image + sizeof h, sizeof program);
    for (const Program& p : program)
        if (!checkProgram(p)) return false;
    crc = h.crc;
    return true;
}

// 512-byte blocks with 256 bytes of the image in each, in order.
bool CustomSet::loadUf2(const uint8_t* file, size_t size) {
    if (size % 512 || size > 4 * kMaxBytes) return false;
    std::vector<uint8_t> image;
    for (size_t at = 0; at < size; at += 512) {
        uint32_t head[4];
        std::memcpy(head, file + at, sizeof head);
        if (head[0] != 0x0A324655 || head[3] != 0x10000000 + kFlashOffset + image.size()) return false;
        image.insert(image.end(), file + at + 32, file + at + 288);
    }
    return load(image.data(), image.size());
}

void Runner::use(const Program* next) {
    p = next;
    usesClk = false;
    if (!p) return;
    std::memcpy(r + 4, p->constant, p->numConst * sizeof(uint32_t));
    for (int i = 0; i < p->numOps; i++) usesClk |= (Op)(p->op[i] & 255) == Op::In && p->op[i] >> 24 == 0;
}

// The module runs this 40000 times a second per channel, so each operation jumps straight to the next one's code
// (GCC / Clang computed goto) instead of going around a switch: about 18 cycles rather than 26 on the RP2350.
// web/compiler.js (CYCLES) holds the cost of each.
uint8_t Runner::run(uint32_t t, uint32_t a, uint32_t b, uint32_t c) {
    static const void* const kCode[] = {&&Move, &&Add, &&Sub, &&Mul, &&Div, &&Mod, &&Shl, &&Shr, &&And, &&Or, &&Xor, &&Lt, &&Gt,
                                        &&Le, &&Ge, &&Eq, &&Ne, &&Select, &&Table, &&Pent, &&Tri, &&Vca, &&Decay, &&Hash,
                                        &&Ones, &&Gain, &&Out, &&Min, &&Max, &&In};
    static_assert(sizeof kCode / sizeof kCode[0] == (size_t)Op::Count, "one entry per operation");
    uint32_t* const reg = r;
    reg[0] = t, reg[1] = a, reg[2] = b, reg[3] = c;
    const uint32_t* i = p->op;
    const uint32_t* const end = i + p->numOps;
    const uint8_t* const table = p->table;
    uint32_t w, x, y;

#define NEXT                          \
    if (i == end) goto done;          \
    w = *i++;                         \
    x = reg[(w >> 16) & 63];          \
    y = reg[(w >> 24) & 63];          \
    goto *kCode[w & 255]
#define OP(name, value)               \
    name:                             \
    reg[(w >> 8) & 63] = (value);     \
    NEXT;

    NEXT;
    OP(Move, x)
    OP(Add, x + y)
    OP(Sub, x - y)
    OP(Mul, x * y)
    OP(Div, ops::divide(x, y))
    OP(Mod, ops::modulo(x, y))
    OP(Shl, ops::shl(x, y))
    OP(Shr, ops::shr(x, y))
    OP(And, x & y)
    OP(Or, x | y)
    OP(Xor, x ^ y)
    OP(Lt, x < y)
    OP(Gt, x > y)
    OP(Le, x <= y)
    OP(Ge, x >= y)
    OP(Eq, x == y)
    OP(Ne, x != y)
    OP(Select, reg[(w >> 8) & 63] ? x : y)
    OP(Table, table[(w >> 24) + 1 + x % table[w >> 24]])
    OP(Pent, ops::pent(x))
    OP(Tri, ops::tri(x))
    OP(Vca, ops::vca(x, y))
    OP(Decay, ops::decay(x, y))
    OP(Hash, ops::hash(x))
    OP(Ones, ops::ones(x))
    OP(Gain, ops::gain(x, y))
    OP(Out, ops::out(x))
    OP(Min, x < y ? x : y)
    OP(Max, x > y ? x : y)
    OP(In, in[w >> 24])
#undef OP
#undef NEXT
done:
    return (uint8_t)reg[p->result];
}

}  // namespace bytebeat
