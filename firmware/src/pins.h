#pragma once
// Pico 2 pin assignment. Source of truth: hardware/docs/Pin map.md (checked against the board netlist 2026-12-09).

namespace pins {

// LEDs: GPIO -> 1k -> LED -> GND (high = on).
constexpr unsigned kLedAlgo8 = 0;   // ALGO column, top
constexpr unsigned kLedAlgo4 = 1;
constexpr unsigned kLedAlgo2 = 2;
constexpr unsigned kLedAlgo1 = 3;   // bottom
constexpr unsigned kLedDly = 4;     // FX LEDs
constexpr unsigned kLedXor = 5;
constexpr unsigned kLedBit = 6;
constexpr unsigned kLedGreen = 7;   // STATUS LED (red/green, common cathode): green = A
constexpr unsigned kLedRed = 8;     //   red = B, both = amber (linked)

// Gates: MMBT3904 inverters with 10k pull-ups to 3V3. Jack high -> GPIO LOW.
constexpr unsigned kGateReset = 9;
constexpr unsigned kGateClock = 10;

// Buttons: 10k pull-up to 3V3, pressed = LOW.
constexpr unsigned kBtnFx = 11;
constexpr unsigned kBtnLink = 15;
constexpr unsigned kBtnEdit = 16;   // A/B

// 74HC4051 selects (both muxes).
constexpr unsigned kMuxS0 = 12;
constexpr unsigned kMuxS1 = 13;
constexpr unsigned kMuxS2 = 14;

// MCP4822 on SPI0.
constexpr unsigned kDacCs = 17;     // ~CS, driven as a plain GPIO (one 16-bit word per CS low)
constexpr unsigned kDacSck = 18;
constexpr unsigned kDacSdi = 19;
constexpr unsigned kDacLdac = 20;   // ~LDAC: pulse low after writing A and B

constexpr unsigned kSpare21 = 21;   // test pads
constexpr unsigned kSpare22 = 22;

// ADC (ADC_VREF = 3V3A from the TPS7A2033).
constexpr unsigned kAdcPitch = 26;  // ADC0
constexpr unsigned kAdcMuxA = 27;   // ADC1: knobs
constexpr unsigned kAdcMuxB = 28;   // ADC2: CVs
constexpr unsigned kAdcInPitch = 0;
constexpr unsigned kAdcInMuxA = 1;
constexpr unsigned kAdcInMuxB = 2;

// Mux A channels (knobs).
namespace muxA {
constexpr int kAlgo = 0, kPitch = 1, kSpread = 2, kA = 3, kB = 4, kC = 5, kTime = 6, kAmount = 7;
}
// Mux B channels (CV inputs; channel 7 is a spare tied to ground through 100k).
namespace muxB {
constexpr int kAlgo = 0, kA = 1, kB = 2, kC = 3, kSpread = 4, kTime = 5, kAmount = 6, kSpare = 7;
}

}  // namespace pins

// Analog scaling (hardware/docs/Pin map.md, "Levels").
namespace scale {
constexpr float kAdcRef = 3.3f;        // 3V3A
constexpr float kCvBias = 1.68f;       // CV inputs: ADC = 1.68 - 0.12 x CV (inverted)
constexpr float kCvGain = 0.12f;
constexpr float kPitchBias = 1.65f;    // PITCH: ADC = 1.65 - 0.33 x V (calibrate per unit)
constexpr float kPitchGain = 0.33f;
constexpr float kOutBias = 3.3f * 12.0f / 45.0f;  // 0.88 V on the output stages' + inputs
// OUT = 6 x OUT_BIAS - 5 x Vdac, Vdac = code x 2.048 / 4096 (gain 1x).
constexpr int kDacZeroCode = 2112;     // ~0 V out
inline float outVolts(int code) { return 6.0f * kOutBias - 5.0f * (static_cast<float>(code) * 2.048f / 4096.0f); }
}  // namespace scale
