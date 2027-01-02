#include "settings.h"

#include <cstddef>
#include <cstring>

#include "hardware/flash.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "pins.h"

namespace settings {

namespace {

constexpr uint32_t kMagic = 0x42594245;  // "BYBE"
constexpr uint32_t kVersion = 3;         // bump when Settings changes layout
constexpr uint32_t kOffset = PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE;

struct Record {
    uint32_t magic, version, size;
    Settings s;
    uint32_t sum;
};
// After the record: which custom equation file has been seen.
struct Seen {
    uint32_t magic, crc, check;      // check = ~crc
};
constexpr uint32_t kSeenOffset = FLASH_PAGE_SIZE * 2, kSeenMagic = 0x4E454553;  // "SEEN"
// Then the LED settings.
struct LedRecord {
    uint32_t magic;
    Leds leds;
    uint32_t sum;
};
constexpr uint32_t kLedOffset = kSeenOffset + 64, kLedMagic = 0x5344454C;  // "LEDS"
static_assert(sizeof(Seen) <= 64 && kLedOffset + sizeof(LedRecord) <= FLASH_PAGE_SIZE * 4);
static_assert(sizeof(Record) <= kSeenOffset, "settings record too big");

static_assert(sizeof(bytebeat::State) == 100 && offsetof(bytebeat::State, set) == 57);

template <typename R>
uint32_t checksum(const R &r) {
    const auto *p = reinterpret_cast<const uint8_t *>(&r);
    uint32_t h = 2166136261u;  // FNV-1a over everything before `sum`
    for (size_t i = 0; i < offsetof(R, sum); ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

// Version 1 (one effect at a time), so an update keeps the calibration.
struct SettingsV1 {
    bool linked, editB;
    uint8_t spread, fx, cvTarget;   // fx: 0 delay, 1 cross-mod, 2 bitcrush
    float stored[2][5];
    bool dcBlock;
    Calibration cal;
};
struct RecordV1 {
    uint32_t magic, version, size;
    SettingsV1 s;
    uint32_t sum;
};
static_assert(sizeof(SettingsV1) == 88 && sizeof(((SettingsV1 *)nullptr)->stored) == sizeof(bytebeat::State::stored));

bool loadV1(Settings &s) {
    RecordV1 r;
    std::memcpy(&r, reinterpret_cast<const void *>(XIP_BASE + kOffset), sizeof r);
    if (r.magic != kMagic || r.version != 1 || r.size != sizeof(SettingsV1) || r.sum != checksum(r)) return false;
    s = defaults();
    s.state.set = bytebeat::Set::GlitchStorm;   // the only set there was
    s.state.linked = r.s.linked;
    s.state.editB = r.s.editB;
    s.state.spread = static_cast<bytebeat::Spread>(r.s.spread % static_cast<int>(bytebeat::Spread::Count));
    constexpr bytebeat::Fx kOld[3] = {bytebeat::Fx::Delay, bytebeat::Fx::Xmod, bytebeat::Fx::Crush};
    s.state.fx = kOld[r.s.fx % 3];
    s.state.cvTarget = r.s.cvTarget ? bytebeat::CvTarget::AOnly : bytebeat::CvTarget::Both;
    std::memcpy(s.state.stored, r.s.stored, sizeof r.s.stored);
    s.dcBlock = r.s.dcBlock;
    s.cal = r.s.cal;
    return true;
}

}  // namespace

uint32_t customSeen = 0;
uint32_t saves = 0, badWrites = 0;
bool secondRead = false;

void slowFlash() {
    // 192 MHz / 6 = 32 MHz, sampled one CPU cycle late: a wide margin for any of the flash chip's read modes.
    hw_write_masked(&qmi_hw->m[0].timing, (6u << QMI_M0_TIMING_CLKDIV_LSB) | (2u << QMI_M0_TIMING_RXDELAY_LSB),
                    QMI_M0_TIMING_CLKDIV_BITS | QMI_M0_TIMING_RXDELAY_BITS);
    (void)qmi_hw->m[0].timing;
    flash_flush_cache();   // nothing read at the old speed stays behind
}
Leds leds;

Settings defaults() {
    Settings s;
    for (float &z : s.cal.cvZero) z = scale::kCvBias;
    s.state.set = bytebeat::Set::Originals;   // what a new module starts with
    s.cal.pitchZero = scale::kPitchBias;
    s.cal.pitchPerVolt = -scale::kPitchGain;
    return s;
}

static bool read(Settings &s) {
    Seen seen;
    std::memcpy(&seen, reinterpret_cast<const void *>(XIP_BASE + kOffset + kSeenOffset), sizeof seen);
    customSeen = seen.magic == kSeenMagic && seen.check == ~seen.crc ? seen.crc : 0;
    LedRecord l;
    std::memcpy(static_cast<void *>(&l), reinterpret_cast<const void *>(XIP_BASE + kOffset + kLedOffset), sizeof l);
    const bool ledsOk = l.magic == kLedMagic && l.sum == checksum(l) && l.leds.brightness >= 0.f && l.leds.brightness <= 1.f &&
                        l.leds.balance >= 0.f && l.leds.balance <= 1.f;
    leds = ledsOk ? l.leds : Leds{};
    Record r;
    std::memcpy(static_cast<void *>(&r), reinterpret_cast<const void *>(XIP_BASE + kOffset), sizeof r);
    if (r.magic != kMagic || (r.version != kVersion && r.version != 2) || r.size != sizeof(Settings) || r.sum != checksum(r)) {
        if (loadV1(s)) return true;  // written in the new format at the next save
        s = defaults();
        return false;
    }
    if (r.version == 2) reinterpret_cast<uint8_t *>(&r.s.state)[offsetof(bytebeat::State, set)] = 0;  // was padding
    s = r.s;
    s.state.sync = bytebeat::ClockSync::Off;  // VCV only for now, and padding in older records
    if (s.state.set >= bytebeat::Set::Count) s.state.set = bytebeat::Set::GlitchStorm;
    return true;
}

bool load(Settings &s) {
    const bool first = read(s);
    slowFlash();
    const bool second = read(s);
    secondRead = second && !first;
    return second;
}

bool save(const Settings &s) {
    alignas(4) static uint8_t page[FLASH_PAGE_SIZE * 4];
    std::memset(page, 0xFF, sizeof page);
    Record r;
    std::memset(static_cast<void *>(&r), 0, sizeof r);  // padding bytes are part of the checksum
    r.magic = kMagic;
    r.version = kVersion;
    r.size = sizeof(Settings);
    std::memcpy(static_cast<void *>(&r.s), &s, sizeof s);
    r.sum = checksum(r);
    std::memcpy(page, &r, sizeof r);
    const Seen seen{kSeenMagic, customSeen, ~customSeen};
    std::memcpy(page + kSeenOffset, &seen, sizeof seen);
    LedRecord l{kLedMagic, leds, 0};
    l.sum = checksum(l);
    std::memcpy(page + kLedOffset, &l, sizeof l);
    // The whole program runs from SRAM (copy_to_ram), so core 1's audio loop never touches flash and can keep
    // running; only core 0 has to keep its own interrupts off while the flash is busy.
    ++saves;
    for (int attempt = 0; attempt < 3; ++attempt) {
        const uint32_t irq = save_and_disable_interrupts();
        flash_range_erase(kOffset, FLASH_SECTOR_SIZE);
        flash_range_program(kOffset, page, sizeof page);
        restore_interrupts(irq);
        slowFlash();
        if (std::memcmp(page, reinterpret_cast<const void *>(XIP_BASE + kOffset), sizeof page) == 0) return true;
        ++badWrites;
    }
    return false;
}

}  // namespace settings
