#include "controls.h"

#include <cmath>
#include <initializer_list>

#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include "pins.h"
#include "steady.h"

namespace controls {

namespace {

Values g_v;
Button g_btn[3];
const unsigned kBtnPin[3] = {pins::kBtnFx, pins::kBtnLink, pins::kBtnEdit};
uint8_t g_btnCount[3];       // debounce counters (scans the raw level has differed from `down`)
float g_knobFilt[8];         // one-pole smoothed knob voltages
bool g_first = true;

constexpr float kKnobAlpha = 0.15f;      // ~6 ms time constant at a 1 kHz scan
constexpr float kKnobDeadband = 0.003f;  // ~0.3 % of travel: ignore ADC noise on a resting knob
constexpr float kCvQuiet = 0.003f;       // ADC volts (25 mV at the jack): smaller differences are smoothed as noise
constexpr float kPitchQuiet = 0.002f;    // ADC volts (6 mV at the jack, 7 cents)
constexpr float kCvHold = 0.01f;         // volts at the jack: a quarter of one step of A, B or C
constexpr int kDebounceScans = 5;        // 5 ms

float adcVolts(unsigned input, int n) {
    adc_select_input(input);
    uint32_t sum = 0;
    for (int i = 0; i < n; ++i) sum += adc_read();
    return static_cast<float>(sum) * (scale::kAdcRef / 4096.0f) / static_cast<float>(n);
}

// Knob travel: the ends of a pot rarely reach exactly 0 / 3.3 V, so 1 %..99 % maps to 0..1.
float knob01(float v) {
    const float x = (v / scale::kAdcRef - 0.01f) / 0.98f;
    return x < 0.f ? 0.f : x > 1.f ? 1.f : x;
}

}  // namespace

void init() {
    adc_init();
    for (unsigned p : {pins::kAdcPitch, pins::kAdcMuxA, pins::kAdcMuxB}) adc_gpio_init(p);
    for (unsigned p : {pins::kMuxS0, pins::kMuxS1, pins::kMuxS2}) {
        gpio_init(p);
        gpio_set_dir(p, GPIO_OUT);
    }
    for (unsigned p : kBtnPin) {
        gpio_init(p);
        gpio_set_dir(p, GPIO_IN);
        gpio_pull_up(p);  // the board has 10k pull-ups too
    }
}

void scan(const Calibration &cal, uint32_t nowMs) {
    float knobV[8], cvV[8];
    for (int ch = 0; ch < 8; ++ch) {
        gpio_put(pins::kMuxS0, ch & 1);
        gpio_put(pins::kMuxS1, (ch >> 1) & 1);
        gpio_put(pins::kMuxS2, (ch >> 2) & 1);
        busy_wait_us(5);  // mux and RC settling
        knobV[ch] = adcVolts(pins::kAdcInMuxA, 4);
        cvV[ch] = adcVolts(pins::kAdcInMuxB, 4);
    }
    const float pitchV = adcVolts(pins::kAdcInPitch, 16);  // more averaging: V/oct wants the low noise

    for (int k = 0; k < 8; ++k) {
        if (g_first) g_knobFilt[k] = knobV[k];
        g_knobFilt[k] += (knobV[k] - g_knobFilt[k]) * kKnobAlpha;
        const float x = knob01(g_knobFilt[k]);
        if (g_first || std::fabs(x - g_v.knob[k]) > kKnobDeadband || x == 0.f || x == 1.f) g_v.knob[k] = x;
    }
    for (int c = 0; c < 7; ++c) {
        g_v.rawCv[c] = g_first ? cvV[c] : steady::smooth(g_v.rawCv[c], cvV[c], kCvQuiet);
        const float volts = (cal.cvZero[c] - g_v.rawCv[c]) / scale::kCvGain;  // inverting stage, nominal gain
        // TIME and AMOUNT aren't held: an envelope has to close the gate all the way.
        const bool held = c != pins::muxB::kTime && c != pins::muxB::kAmount;
        g_v.cv[c] = held && !g_first ? steady::hold(g_v.cv[c], volts, kCvHold) : volts;
    }
    g_v.rawPitch = g_first ? pitchV : steady::smooth(g_v.rawPitch, pitchV, kPitchQuiet);
    g_v.pitchCv = (g_v.rawPitch - cal.pitchZero) / cal.pitchPerVolt;
    g_first = false;

    for (int b = 0; b < 3; ++b) {
        Button &btn = g_btn[b];
        btn.pressed = btn.released = false;
        const bool level = !gpio_get(kBtnPin[b]);  // pressed = low
        if (level == btn.down) {
            g_btnCount[b] = 0;
        } else if (++g_btnCount[b] >= kDebounceScans) {
            g_btnCount[b] = 0;
            btn.down = level;
            btn.pressed = level;
            btn.released = !level;
            if (level) btn.downSinceMs = nowMs;
        }
    }
}

const Values &values() { return g_v; }
const Button &fx() { return g_btn[0]; }
const Button &link() { return g_btn[1]; }
const Button &edit() { return g_btn[2]; }

}  // namespace controls
