// Bytebeat hardware test (bring-up for board v0.1). Build: `make firmware-hwtest` -> build/firmware-hwtest/bytebeat_hwtest.uf2
//
// Power-up: every LED in turn (ALGO 8 4 2 1, DLY XOR BIT, STATUS green, red, amber), then:
//   ALGO LEDs   ALGO knob as a 4-bit number (0..15); hold A/B to show the ALGO CV instead (-5 V..+5 V -> 0..15)
//   STATUS LED  green = CLOCK gate high, red = RESET gate high (both = amber)
//   LINK held   lamp test: every LED on
//   FX          next output mode; the lit FX LED shows it:
//                 DLY  TONE  sine, OUT A 220 Hz, OUT B 440 Hz, about +-4.5 V
//                 XOR  DC    OUT A from the A knob, OUT B from the B knob, whole DAC range (+5.28 .. -4.96 V)
//                 BIT  ZERO  both at code 2112 (about 0 V): measure the output offset
//                 none OFF   DAC shut down (its outputs switch to ~500k to ground: jacks about +1.05 V)
// USB serial (any baud): every reading in real units, twice a second.
//
// Core 0 scans the controls and prints; core 1 writes the DAC at 40 kHz.

#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "mcp4822.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pins.h"

namespace {

enum Mode { kTone = 0, kDc, kZero, kOff, kModes };
const char *const kModeName[kModes] = {"TONE 220/440 Hz", "DC from knobs A/B", "ZERO (code 2112)", "OFF (DAC shut down: expect about +1.05 V)"};

constexpr unsigned kSampleRate = 40000;  // 25 us per sample
constexpr unsigned kPeriodUs = 1000000 / kSampleRate;

volatile int g_mode = kTone;
volatile uint16_t g_dc_a = scale::kDacZeroCode, g_dc_b = scale::kDacZeroCode;
volatile uint32_t g_late = 0;  // samples started after their due time

int16_t g_sine[256];

void core1_audio() {
    uint32_t phase_a = 0, phase_b = 0;
    const uint32_t step_a = static_cast<uint32_t>(220.0 * 4294967296.0 / kSampleRate);
    const uint32_t step_b = static_cast<uint32_t>(440.0 * 4294967296.0 / kSampleRate);
    int last_mode = -1;
    absolute_time_t next = get_absolute_time();
    while (true) {
        next = delayed_by_us(next, kPeriodUs);
        const int mode = g_mode;
        if (mode == kOff) {
            if (last_mode != kOff) mcp4822::shutdown();
        } else {
            uint16_t a = scale::kDacZeroCode, b = scale::kDacZeroCode;
            if (mode == kTone) {
                phase_a += step_a;
                phase_b += step_b;
                a = static_cast<uint16_t>(scale::kDacZeroCode + g_sine[phase_a >> 24]);
                b = static_cast<uint16_t>(scale::kDacZeroCode + g_sine[phase_b >> 24]);
            } else if (mode == kDc) {
                a = g_dc_a;
                b = g_dc_b;
            }
            mcp4822::write(a, b);
        }
        last_mode = mode;
        if (time_reached(next)) g_late = g_late + 1;
        else busy_wait_until(next);
    }
}

void out_init(unsigned pin) {
    gpio_init(pin);
    gpio_put(pin, 0);
    gpio_set_dir(pin, GPIO_OUT);
}

void in_init(unsigned pin) {  // the board has 10k pull-ups; the internal one only helps a bare Pico
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

const unsigned kLeds[] = {pins::kLedAlgo8, pins::kLedAlgo4, pins::kLedAlgo2, pins::kLedAlgo1, pins::kLedDly,
                          pins::kLedXor,   pins::kLedBit,   pins::kLedGreen, pins::kLedRed};

float adc_volts(unsigned input) {  // average of 8 conversions
    adc_select_input(input);
    uint32_t sum = 0;
    for (int i = 0; i < 8; ++i) sum += adc_read();
    return static_cast<float>(sum) * (scale::kAdcRef / 4096.0f / 8.0f);
}

struct Readings {
    float knob[8];    // volts at the ADC (0 = fully CCW, 3.3 = fully CW)
    float cv_raw[8];  // volts at the ADC
    float pitch_raw;
    bool reset, clock, fx, link, edit;
};

void scan(Readings &r) {
    for (int ch = 0; ch < 8; ++ch) {
        gpio_put(pins::kMuxS0, ch & 1);
        gpio_put(pins::kMuxS1, (ch >> 1) & 1);
        gpio_put(pins::kMuxS2, (ch >> 2) & 1);
        busy_wait_us(5);  // mux and RC settling (as CVSpeak)
        r.knob[ch] = adc_volts(pins::kAdcInMuxA);
        r.cv_raw[ch] = adc_volts(pins::kAdcInMuxB);
    }
    r.pitch_raw = adc_volts(pins::kAdcInPitch);
    r.reset = !gpio_get(pins::kGateReset);  // inverted by the transistor stage
    r.clock = !gpio_get(pins::kGateClock);
    r.fx = !gpio_get(pins::kBtnFx);
    r.link = !gpio_get(pins::kBtnLink);
    r.edit = !gpio_get(pins::kBtnEdit);
}

float cv_volts(float adc) { return (scale::kCvBias - adc) / scale::kCvGain; }
float pitch_volts(float adc) { return (scale::kPitchBias - adc) / scale::kPitchGain; }

int to_nibble(float x01) {  // 0..1 -> 0..15
    int n = static_cast<int>(x01 * 16.0f);
    return n < 0 ? 0 : n > 15 ? 15 : n;
}

void show_algo(int n) {
    gpio_put(pins::kLedAlgo8, n & 8);
    gpio_put(pins::kLedAlgo4, n & 4);
    gpio_put(pins::kLedAlgo2, n & 2);
    gpio_put(pins::kLedAlgo1, n & 1);
}

void print(const Readings &r) {
    static const char *const kKnob[8] = {"ALGO", "PITCH", "SPRD", "A", "B", "C", "TIME", "AMT"};
    static const char *const kCv[8] = {"ALGO", "A", "B", "C", "SPRD", "TIME", "AMT", "spare"};
    printf("\nknobs %%  ");
    for (int i = 0; i < 8; ++i) printf(" %s %3.0f", kKnob[i], static_cast<double>(r.knob[i] * (100.0f / scale::kAdcRef)));
    printf("\nCV V    ");
    for (int i = 0; i < 7; ++i) printf(" %s %+5.2f", kCv[i], static_cast<double>(cv_volts(r.cv_raw[i])));
    printf("  (spare ADC %.3f V, should be ~0)", static_cast<double>(r.cv_raw[7]));
    printf("\nPITCH %+6.3f V (ADC %.3f)  gates RESET %d CLOCK %d  buttons FX %d LINK %d A/B %d",
           static_cast<double>(pitch_volts(r.pitch_raw)), static_cast<double>(r.pitch_raw), r.reset, r.clock, r.fx, r.link,
           r.edit);
    const int mode = g_mode;
    printf("\nout   %s", kModeName[mode]);
    if (mode == kDc)
        printf(": A code %4u -> %+5.2f V, B code %4u -> %+5.2f V", g_dc_a, static_cast<double>(scale::outVolts(g_dc_a)), g_dc_b,
               static_cast<double>(scale::outVolts(g_dc_b)));
    if (mode == kZero) printf(": expect %+5.3f V on both", static_cast<double>(scale::outVolts(scale::kDacZeroCode)));
    printf("   late samples %lu\n", static_cast<unsigned long>(g_late));
}

}  // namespace

int main() {
    stdio_init_all();

    for (unsigned p : kLeds) out_init(p);
    for (unsigned p : {pins::kMuxS0, pins::kMuxS1, pins::kMuxS2}) out_init(p);
    for (unsigned p : {pins::kGateReset, pins::kGateClock, pins::kBtnFx, pins::kBtnLink, pins::kBtnEdit}) in_init(p);
    for (unsigned p : {pins::kSpare21, pins::kSpare22}) in_init(p);

    adc_init();
    for (unsigned p : {pins::kAdcPitch, pins::kAdcMuxA, pins::kAdcMuxB}) adc_gpio_init(p);

    for (int i = 0; i < 256; ++i) g_sine[i] = static_cast<int16_t>(1800.0 * std::sin(i * 2.0 * M_PI / 256.0));  // +-4.4 V
    mcp4822::init();
    mcp4822::write(scale::kDacZeroCode, scale::kDacZeroCode);

    // Lamp test: each LED in turn, then the STATUS LED amber.
    for (unsigned p : kLeds) {
        gpio_put(p, 1);
        sleep_ms(200);
        gpio_put(p, 0);
    }
    gpio_put(pins::kLedGreen, 1);
    gpio_put(pins::kLedRed, 1);
    sleep_ms(400);
    gpio_put(pins::kLedGreen, 0);
    gpio_put(pins::kLedRed, 0);

    multicore_launch_core1(core1_audio);
    printf("Bytebeat hardware test (board v0.1)\n");

    Readings r{};
    bool fx_was = false;
    absolute_time_t next_print = make_timeout_time_ms(500);
    while (true) {
        scan(r);

        if (r.fx && !fx_was) g_mode = (g_mode + 1) % kModes;  // ~2 ms scan period: buttons need no extra debounce here
        fx_was = r.fx;
        // Clamp before publishing: core 1 may read these at any moment, and 4096 would wrap to code 0.
        auto code = [](float v) {
            const int c = static_cast<int>(v * (4095.0f / scale::kAdcRef) + 0.5f);
            return static_cast<uint16_t>(c < 0 ? 0 : c > 4095 ? 4095 : c);
        };
        g_dc_a = code(r.knob[pins::muxA::kA]);
        g_dc_b = code(r.knob[pins::muxA::kB]);

        if (r.link) {
            for (unsigned p : kLeds) gpio_put(p, 1);
        } else {
            const float algo = r.edit ? (cv_volts(r.cv_raw[pins::muxB::kAlgo]) + 5.0f) / 10.0f : r.knob[pins::muxA::kAlgo] / scale::kAdcRef;
            show_algo(to_nibble(algo));
            const int mode = g_mode;
            gpio_put(pins::kLedDly, mode == kTone);
            gpio_put(pins::kLedXor, mode == kDc);
            gpio_put(pins::kLedBit, mode == kZero);
            gpio_put(pins::kLedGreen, r.clock);
            gpio_put(pins::kLedRed, r.reset);
        }

        if (time_reached(next_print)) {
            next_print = make_timeout_time_ms(500);
            print(r);
        }
        sleep_ms(2);
    }
}
