// Renders stereo WAVs for listening outside VCV: `make render`.
//   build/render/eqNN.wav   each equation, 4 s at mid settings, PITCH 8 kHz, SPREAD offset 0.3
//   build/render/originals/NN name.wav   our own equations: 5 s each at mid, low and high knob settings, mono
//   build/render/fx.wav     equation 0 through each effect, 4 s each: delay, cross-mod, bitcrush, filter, gate
#include <cstdint>
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "bytebeat/engine.h"

static bool writeWavStereo(const std::string& path, const std::vector<float>& lr, int sr) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    auto u32 = [f](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [f](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    const uint32_t bytes = (uint32_t)lr.size() * 2;
    std::fwrite("RIFF", 1, 4, f), u32(36 + bytes), std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16), u16(1), u16(2), u32(sr), u32(sr * 4), u16(4), u16(16);
    std::fwrite("data", 1, 4, f), u32(bytes);
    for (float s : lr) {
        s = s > 1.f ? 1.f : s < -1.f ? -1.f : s;
        const int16_t v = (int16_t)(s * 32767.f * 0.7f);
        std::fwrite(&v, 2, 1, f);
    }
    std::fclose(f);
    return true;
}

// Removes DC, as the hardware's output capacitor (and the VCV module) does.
struct DcBlock {
    float x1 = 0, y1 = 0;
    float operator()(float x) { y1 = x - x1 + 0.9995f * y1, x1 = x; return y1; }
};

int main() {
    const int sr = 48000;
    mkdir("build", 0755), mkdir("build/render", 0755);
    for (int q = 0; q < bytebeat::kNumEquations; q++) {
        bytebeat::Engine e;
        e.init(sr);
        e.state.set = bytebeat::Set::GlitchStorm;
        e.in.knob[bytebeat::K_ALGO] = (q + 0.5f) / bytebeat::kNumEquations;
        e.in.knob[bytebeat::K_PITCH] = 5.f / 7.f;   // 2^13 = 8192 Hz
        e.in.spread = 0.3f;
        std::vector<float> lr;
        DcBlock dl, dr;
        for (int i = 0; i < 4 * sr; i++) {
            float a, b;
            e.process(a, b);
            lr.push_back(dl(a)), lr.push_back(dr(b));
        }
        char name[64];
        std::snprintf(name, sizeof name, "build/render/eq%02d.wav", q);
        writeWavStereo(name, lr, sr);
    }
    mkdir("build/render/originals", 0755);
    const char* names[] = {"plucks", "bit count", "gray", "drums", "chords", "ratchet", "swarm", "sync", "talker",
                           "euclid", "chirps", "gamelan", "arcade", "drawbars", "tape chop", "strum"};
    for (int q = 0; q < bytebeat::kNumEquations; q++) {
        std::vector<float> lr;
        DcBlock dl;
        for (float k : {0.5f, 0.25f, 0.8f}) {
            bytebeat::Engine o;
            o.init(sr);
            o.state.set = bytebeat::Set::Originals;
            o.in.knob[bytebeat::K_ALGO] = (q + 0.5f) / bytebeat::kNumEquations;
            o.in.knob[bytebeat::K_PITCH] = 5.f / 7.f;
            for (int i : {bytebeat::K_A, bytebeat::K_B, bytebeat::K_C}) o.in.knob[i] = k;
            for (int i = 0; i < 5 * sr; i++) {
                float a, b;
                o.process(a, b);
                a = dl(a);
                lr.push_back(a), lr.push_back(a);
            }
        }
        char name[64];
        std::snprintf(name, sizeof name, "build/render/originals/%02d %s.wav", q, names[q]);
        writeWavStereo(name, lr, sr);
    }
    bytebeat::Engine e;
    e.init(sr);
    e.in.knob[bytebeat::K_PITCH] = 5.f / 7.f;
    std::vector<float> lr;
    DcBlock dl, dr;
    const bytebeat::Fx fx[] = {bytebeat::Fx::Delay, bytebeat::Fx::Xmod, bytebeat::Fx::Crush,
                               bytebeat::Fx::Filter, bytebeat::Fx::Gate};
    for (auto f : fx) {
        e.state.fx = f;
        for (int i = 0; i < 4 * sr; i++) {
            const float ramp = (float)i / (4 * sr);
            if (f == bytebeat::Fx::Gate) e.in.cvFx = i % (sr / 4) < 100 ? 5.f : 0.f;   // plucked four times a second
            e.in.fxTime = f == bytebeat::Fx::Delay ? 0.55f : ramp;
            e.in.fxAmount = f == bytebeat::Fx::Delay ? 0.6f : f == bytebeat::Fx::Gate ? 0.f : 0.8f;
            float a, b;
            e.process(a, b);
            lr.push_back(dl(a)), lr.push_back(dr(b));
        }
    }
    writeWavStereo("build/render/fx.wav", lr, sr);
    std::printf("wrote build/render/eq00..eq%02d.wav and fx.wav\n", bytebeat::kNumEquations - 1);
    return 0;
}
