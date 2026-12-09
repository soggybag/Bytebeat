#pragma once
// MCP4822 dual 12-bit DAC on SPI0 (Microchip DS20002249B).
// Command word: bit 15 = channel (0 = A, 1 = B), bit 13 = GA (1 = gain 1x; 2x needs VDD > 4.096 V,
// and ours runs on 3V3A), bit 12 = SHDN (1 = output on), bits 11..0 = data.
// Both channels are written, then ~LDAC is pulsed so they change on the same instant.

#include <cstdint>

namespace mcp4822 {

void init(unsigned baud_hz = 20000000);       // up to 20 MHz
void write(uint16_t code_a, uint16_t code_b);  // 0..4095 each; latches both with ~LDAC
void shutdown();                               // both off: outputs switch to ~500k to ground, so OUT A / B sit near +1.05 V

}  // namespace mcp4822
