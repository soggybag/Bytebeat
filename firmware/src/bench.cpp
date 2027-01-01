// Bytebeat bench firmware: runs the module's audio loop on a bare Pico 2 (no board needed) and measures it.
// Build: `make firmware-bench` -> build/firmware-bench/bytebeat_bench.uf2. Results over USB serial.
//
// Core 1 runs exactly the module's per-sample work (engine.process(), DC removal, MCP4822 write) at 48 kHz and
// counts CPU cycles per sample with the Cortex-M33 cycle counter. Core 0 steps the engine through every
// equation x effect x mode (4 linked SPREAD modes + free), 25 ms each, with every knob and CV pushed to
// extreme or random values, PITCH at the top, a 20 Hz clock and resets on alternate passes. Halfway through each
// pass it writes the settings sector, as the module does, and counts late samples while the flash is busy.
//
// Two passes per equation set (GlitchStorm, Originals, custom if loaded), then a summary: for each set and effect,
// the worst single sample, the highest average of any one setting, and the late samples. An average over 100 %
// can't keep up at all (pitch and tempo would sag); a peak over 100 % is one late sample, caught up on the next.
// The bench then stops. Any key prints the summary again.
//
// The first 64 samples after each change of setting aren't counted: turning effects on does all their set-up at
// once, which the module only does when FX is pressed.
//
// Flash check: at power-up it loads the settings, saves them with DC removal flipped, reads that back, then saves
// the original settings again. So the module's calibration and settings survive a bench run.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "bytebeat/engine.h"
#include "hardware/clocks.h"
#include "hardware/structs/m33.h"
#include "mcp4822.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pins.h"
#include "settings.h"

namespace bb = bytebeat;

namespace {

constexpr float kSampleRate = static_cast<float>(BYTEBEAT_RATE);
constexpr uint32_t kPeriod = SYS_CLK_HZ / BYTEBEAT_RATE;   // cycles per sample
constexpr int kFxCases = bb::kNumFx + 1;                      // each effect alone, then all at once
constexpr int kModes = 5;                                     // Offset, Detune, Vars, Neighbour, free
constexpr int kScenarios = 16 * kFxCases * kModes;
constexpr uint32_t kScenarioMs = 25;
constexpr int kSkip = 64;                                     // samples not counted after a change of setting
const char *const kModeNames[kModes] = {"Offset", "Detune", "Vars", "Neighbour", "free"};
const char *const kSetNames[3] = {"GlitchStorm", "Originals", "Custom"};
const char *const kFxNames[kFxCases] = {"OFF", "BIT", "XOR", "FLT", "DLY", "LPG", "ALL"};

// Core 0 -> core 1: the scenario (inputs + state) through a sequence lock, and its number.
std::atomic<uint32_t> g_seq{0};
std::atomic<int> g_scn{-1};
bb::Inputs g_in;
bb::State g_state;
std::atomic<bool> g_clockOn{false};

// Core 1 -> core 0: per-scenario statistics (read by core 0 between passes; a torn read only blurs one number).
uint32_t g_maxCyc[kScenarios], g_lateIn[kScenarios];
uint64_t g_sumCyc[kScenarios];
uint32_t g_count[kScenarios];
std::atomic<uint32_t> g_late{0};

// Per set and effect, over both passes.
struct Row {
    uint32_t maxCyc, late, count;
    float maxAvg;
    int maxScn, avgScn;
};
Row g_rows[3][kFxCases];

bb::Engine g_engine;

inline uint32_t cycles() { return m33_hw->dwt_cyccnt; }

void core1_audio() {
    m33_hw->demcr |= 1u << 24;      // TRCENA: turn on the DWT (each core has its own)
    m33_hw->dwt_cyccnt = 0;
    m33_hw->dwt_ctrl |= 1u;         // CYCCNTENA
    bb::Engine &e = g_engine;
    const float dcK = std::exp(-2.f * 3.14159265f * 8.f / kSampleRate);
    float dcX[2] = {}, dcY[2] = {};
    int n = 0, scn = -1, skip = 0;
    uint32_t gateCount = 0;
    uint32_t next = cycles();
    while (true) {
        next += kPeriod;
        const uint32_t c0 = cycles();

        if ((n % bb::Engine::kControlEvery) == 0) {   // as the module: inputs every 32 samples
            for (;;) {
                const uint32_t s0 = g_seq.load(std::memory_order_acquire);
                if (s0 & 1) continue;
                const int sNow = g_scn.load(std::memory_order_relaxed);
                std::memcpy(static_cast<void *>(&e.in), &g_in, sizeof g_in);
                bb::State st;
                if (sNow != scn) st = g_state;
                std::atomic_thread_fence(std::memory_order_acquire);
                if (g_seq.load(std::memory_order_relaxed) != s0) continue;
                if (sNow != scn) {   // a setting that fell behind must not make the next one late
                    e.state = st, scn = sNow, skip = kSkip;
                    next = cycles() + kPeriod;
                }
                break;
            }
        }
        // Gates: a 20 Hz clock (both edges every 1000 samples) and a reset every 0.5 s, when switched on.
        ++gateCount;
        const bool gates = g_clockOn.load(std::memory_order_relaxed);
        e.in.clock = gates && ((gateCount / 1000) & 1);
        e.in.reset = gates && (gateCount % 20000) < 200;

        float y[2];
        e.process(y[0], y[1]);
        uint16_t code[2];
        for (int i = 0; i < 2; ++i) {
            dcY[i] = y[i] - dcX[i] + dcK * dcY[i];    // DC removal on: the heavier case
            dcX[i] = y[i];
            const int c = scale::kDacZeroCode - static_cast<int>(std::lround(2000.f * dcY[i]));
            code[i] = static_cast<uint16_t>(c < 0 ? 0 : c > 4095 ? 4095 : c);
        }
        mcp4822::write(code[0], code[1]);
        if (++n >= bb::Engine::kControlEvery) n = 0;

        const uint32_t dc = cycles() - c0;
        const bool counted = scn >= 0 && skip == 0;
        if (skip > 0) --skip;
        if (counted) {
            if (dc > g_maxCyc[scn]) g_maxCyc[scn] = dc;
            g_sumCyc[scn] += dc;
            ++g_count[scn];
        }
        if (static_cast<int32_t>(cycles() - next) >= 0) {
            if (counted) g_late.fetch_add(1, std::memory_order_relaxed), ++g_lateIn[scn];
        } else {
            while (static_cast<int32_t>(cycles() - next) < 0) tight_loop_contents();
        }
    }
}

uint32_t rng = 12345;
float rnd() {   // 0..1
    rng = rng * 1664525u + 1013904223u;
    return static_cast<float>(rng >> 8) / 16777216.f;
}
float pick() {  // extremes half the time, else anywhere
    const float r = rnd();
    return r < 0.25f ? 0.f : r < 0.5f ? 1.f : rnd();
}

void publish(int scn, int pass) {
    const int eq = scn % 16, fx = (scn / 16) % kFxCases, mode = scn / (16 * kFxCases);
    bb::Inputs in;
    in.knob[bb::K_ALGO] = (eq + 0.5f) / 16.f;
    in.knob[bb::K_A] = pick(), in.knob[bb::K_B] = pick(), in.knob[bb::K_C] = pick();
    in.knob[bb::K_PITCH] = (pass & 1) ? 1.f : pick();          // odd passes: PITCH at the top
    in.spread = pick(), in.fxTime = pick(), in.fxAmount = 1.f;
    in.cvA = 10.f * rnd() - 5.f, in.cvB = 10.f * rnd() - 5.f, in.cvC = 10.f * rnd() - 5.f;
    in.cvPitch = (pass & 1) ? 5.f : 10.f * rnd() - 5.f;
    in.cvFx = 10.f * rnd() - 5.f, in.cvSpread = 10.f * rnd() - 5.f, in.cvTime = 10.f * rnd() - 5.f;
    bb::State st;
    st.linked = mode < 4;
    st.spread = static_cast<bb::Spread>(mode < 4 ? mode : 0);
    st.fx = fx < bb::kNumFx ? static_cast<bb::Fx>(fx) : bb::Fx::Delay;
    st.fxHeld = fx < bb::kNumFx ? 0 : (1u << bb::kNumFx) - 2;
    for (int f = 1; f < bb::kNumFx; ++f) st.fxStored[f][0] = pick(), st.fxStored[f][1] = 1.f;
    st.editB = false;
    // Two passes each: GlitchStorm, our own, custom (if an equation file is loaded).
    st.set = static_cast<bb::Set>(((pass - 1) >> 1) % (g_engine.custom ? 3 : 2));
    for (int c = 0; c < 2; ++c) {                               // free mode: each channel its own settings
        st.stored[c][bb::K_ALGO] = c ? ((eq + 7) % 16 + 0.5f) / 16.f : in.knob[bb::K_ALGO];
        for (int k = bb::K_A; k < bb::K_CHANNEL_COUNT; ++k) st.stored[c][k] = c ? pick() : in.knob[k];
    }
    g_seq.fetch_add(1, std::memory_order_acquire);
    std::atomic_thread_fence(std::memory_order_release);
    g_in = in;
    g_state = st;
    g_scn.store(scn, std::memory_order_relaxed);
    g_seq.fetch_add(1, std::memory_order_release);
}

void name(int scn, char *buf, size_t len) {
    snprintf(buf, len, "eq %2d %s %-9s", scn % 16 + 1, kFxNames[(scn / 16) % kFxCases], kModeNames[scn / (16 * kFxCases)]);
}

void summary(uint32_t budget, int sets) {
    const float pc = 100.f / static_cast<float>(budget);
    printf("\nSUMMARY (%% of the %lu-cycle budget)\n", static_cast<unsigned long>(budget));
    for (int set = 0; set < sets; ++set) {
        printf("%s\n  FX   worst sample                        highest average                     late\n", kSetNames[set]);
        for (int f = 0; f < kFxCases; ++f) {
            const Row &r = g_rows[set][f];
            char a[40], b[40];
            name(r.maxScn, a, sizeof a), name(r.avgScn, b, sizeof b);
            printf("  %s %6.1f %%  %s   %6.1f %%  %s  %lu of %lu\n", kFxNames[f], static_cast<double>(pc * static_cast<float>(r.maxCyc)), a,
                   static_cast<double>(pc * r.maxAvg), b, static_cast<unsigned long>(r.late), static_cast<unsigned long>(r.count));
        }
    }
    printf("Done. Press any key to print this again.\n");
}

}  // namespace

int main() {
    stdio_init_all();
    while (!stdio_usb_connected()) sleep_ms(100);   // starts when a serial monitor opens the port
    sleep_ms(200);

    const uint32_t hz = clock_get_hz(clk_sys);
    const uint32_t budget = hz / BYTEBEAT_RATE;
    printf("\nBytebeat bench: clk_sys %lu MHz, budget %lu cycles per sample (48 kHz)\n",
           static_cast<unsigned long>(hz / 1000000), static_cast<unsigned long>(budget));

    // Flash persistence check.
    Settings s;
    const bool loaded = settings::load(s);
    printf("Flash: settings %s, DC removal %s. ", loaded ? "loaded" : "blank / defaults", s.dcBlock ? "on" : "off");
    s.dcBlock = !s.dcBlock;
    const uint64_t f0 = time_us_64();
    settings::save(s);
    const unsigned long saved = static_cast<unsigned long>(time_us_64() - f0);
    Settings back;
    const bool ok = settings::load(back) && back.dcBlock == s.dcBlock;
    s.dcBlock = !s.dcBlock;
    settings::save(s);   // as they were
    printf("Test save %s (%lu us). Settings put back: %s.\n", ok ? "PASS" : "FAIL", saved,
           settings::load(back) && back.dcBlock == s.dcBlock ? "PASS" : "FAIL");

    mcp4822::init();   // SPI runs with nothing attached; the write time is what counts
    g_engine.init(kSampleRate);
    static bb::CustomSet custom;
    if (custom.load(reinterpret_cast<const uint8_t *>(XIP_BASE + bb::CustomSet::kFlashOffset), bb::CustomSet::kMaxBytes))
        g_engine.custom = &custom;
    printf("Custom equations: %s\n", g_engine.custom ? "loaded" : "none");
    multicore_launch_core1(core1_audio);

    const int sets = g_engine.custom ? 3 : 2;
    printf("%d passes, about %d s each\n", 2 * sets, static_cast<int>(kScenarios * kScenarioMs / 1000 + 1));
    for (int pass = 1; pass <= 2 * sets; ++pass) {
        std::memset(g_maxCyc, 0, sizeof g_maxCyc);
        std::memset(g_sumCyc, 0, sizeof g_sumCyc);
        std::memset(g_count, 0, sizeof g_count);
        std::memset(g_lateIn, 0, sizeof g_lateIn);
        g_clockOn = !(pass & 1);                                // even passes: clock + reset running
        const uint32_t late0 = g_late.load();
        uint32_t lateSave = 0, saveUs = 0;
        for (int scn = 0; scn < kScenarios; ++scn) {
            publish(scn, pass);
            if (scn == kScenarios / 2) {                        // the module's settings save, mid-pass
                const uint32_t l0 = g_late.load();
                const uint64_t t0 = time_us_64();
                settings::save(s);
                saveUs = static_cast<uint32_t>(time_us_64() - t0);
                sleep_ms(2);
                lateSave = g_late.load() - l0;
            }
            sleep_ms(kScenarioMs);
        }
        g_scn = -1;
        sleep_ms(5);

        for (int i = 0; i < kScenarios; ++i) {
            if (!g_count[i]) continue;
            Row &r = g_rows[(pass - 1) >> 1][(i / 16) % kFxCases];
            const float mean = static_cast<float>(g_sumCyc[i]) / static_cast<float>(g_count[i]);
            if (g_maxCyc[i] > r.maxCyc) r.maxCyc = g_maxCyc[i], r.maxScn = i;
            if (mean > r.maxAvg) r.maxAvg = mean, r.avgScn = i;
            r.late += g_lateIn[i], r.count += g_count[i];
        }

        // Worst five scenarios, average load.
        static int order[kScenarios];
        for (int i = 0; i < kScenarios; ++i) order[i] = i;
        std::partial_sort(order, order + 5, order + kScenarios,
                          [](int a, int b) { return g_maxCyc[a] > g_maxCyc[b]; });
        uint64_t sum = 0, cnt = 0;
        for (int i = 0; i < kScenarios; ++i) sum += g_sumCyc[i], cnt += g_count[i];
        const float avg = cnt ? static_cast<float>(sum) / static_cast<float>(cnt) : 0.f;
        printf("\nPass %d (%s equations, %s, PITCH %s): average %.0f cycles = %.1f %% of the budget\n", pass,
               kSetNames[static_cast<int>(g_state.set)],
               (pass & 1) ? "gates off" : "clock + reset", (pass & 1) ? "top" : "random",
               static_cast<double>(avg), static_cast<double>(100.f * avg / budget));
        for (int i = 0; i < 5; ++i) {
            char buf[40];
            name(order[i], buf, sizeof buf);
            printf("  worst %d: %s  %5lu cycles = %5.1f %%  late %lu\n", i + 1, buf,
                   static_cast<unsigned long>(g_maxCyc[order[i]]),
                   static_cast<double>(100.f * g_maxCyc[order[i]] / budget),
                   static_cast<unsigned long>(g_lateIn[order[i]]));
        }
        const uint32_t late = g_late.load() - late0;
        printf("  late samples this pass: %lu (during the %lu us flash write: %lu)  %s\n",
               static_cast<unsigned long>(late), static_cast<unsigned long>(saveUs),
               static_cast<unsigned long>(lateSave),
               late == 0 && g_maxCyc[order[0]] < budget * 7 / 10 ? "PASS" : "CHECK");
    }

    for (;;) {
        summary(budget, sets);
        getchar();
    }
}
