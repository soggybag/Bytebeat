#pragma once
// Settings kept in the last 4 KB flash sector: the engine State (link / edit / FX / SPREAD mode / CV target /
// stored knobs), DC removal, and the input calibration.

#include <cstdint>

#include "bytebeat/engine.h"

struct Calibration {
    float cvZero[7];        // ADC volts with nothing patched, per CV input (mux B channels 0..6); nominal 1.68
    float pitchZero;        // PITCH ADC volts at 0 V (nominal 1.65)
    float pitchPerVolt;     // ADC volts per input volt (nominal -0.33: the stage inverts)
};

struct Settings {
    bytebeat::State state;
    bool dcBlock = true;
    Calibration cal;
};

namespace settings {

Settings defaults();
bool load(Settings &s);        // false (and s = defaults) if the sector is blank, old or corrupt

// Slows flash reads down. The boot ROM sets their speed as a fraction of the CPU clock, chosen for 150 MHz. It puts that
// back after every write, so call this again before reading.
void slowFlash();
extern bool secondRead;        // load() only managed it after slowFlash()
// Erase + program (~50 ms with core 0's interrupts off), then read back and, if it differs, try again: false if it never
// took. Core 1 must run from RAM.
bool save(const Settings &s);

// For the serial readout: saves since power-up, and how many tries didn't read back right.
extern uint32_t saves, badWrites;

// The crc of the last custom equation file the module switched to, 0 = none. load() reads it and save() writes it, beside
// the settings rather than in them, so older firmware still reads the settings (and the calibration).
extern uint32_t customSeen;

// LED brightness (0..1) and the STATUS LED's balance (0.5 = both colours full, lower = less red, higher = less green).
// Kept beside the settings for the same reason.
struct Leds {
    float brightness = 1.f, balance = 0.5f;
};
extern Leds leds;

}  // namespace settings
