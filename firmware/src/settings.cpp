#include "settings.h"

#include <cstddef>
#include <cstring>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pins.h"

namespace settings {

namespace {

constexpr uint32_t kMagic = 0x42594245;  // "BYBE"
constexpr uint32_t kVersion = 1;         // bump when Settings changes layout
constexpr uint32_t kOffset = PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE;

struct Record {
    uint32_t magic, version, size;
    Settings s;
    uint32_t sum;
};
static_assert(sizeof(Record) <= FLASH_PAGE_SIZE * 4, "settings record too big");

uint32_t checksum(const Record &r) {
    const auto *p = reinterpret_cast<const uint8_t *>(&r);
    uint32_t h = 2166136261u;  // FNV-1a over everything before `sum`
    for (size_t i = 0; i < offsetof(Record, sum); ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

}  // namespace

Settings defaults() {
    Settings s;
    for (float &z : s.cal.cvZero) z = scale::kCvBias;
    s.cal.pitchZero = scale::kPitchBias;
    s.cal.pitchPerVolt = -scale::kPitchGain;
    return s;
}

bool load(Settings &s) {
    Record r;
    std::memcpy(static_cast<void *>(&r), reinterpret_cast<const void *>(XIP_BASE + kOffset), sizeof r);
    if (r.magic != kMagic || r.version != kVersion || r.size != sizeof(Settings) || r.sum != checksum(r)) {
        s = defaults();
        return false;
    }
    s = r.s;
    return true;
}

void save(const Settings &s) {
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
    // The whole program runs from SRAM (copy_to_ram), so core 1's audio loop never touches flash and can keep
    // running; only core 0 has to keep its own interrupts off while the flash is busy.
    const uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(kOffset, FLASH_SECTOR_SIZE);
    flash_range_program(kOffset, page, sizeof page);
    restore_interrupts(irq);
}

}  // namespace settings
