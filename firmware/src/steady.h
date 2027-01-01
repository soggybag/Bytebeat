#pragma once
// Steadies a CV reading without slowing it down: converter noise is smoothed hard, a real move passes at once.
// No Pico code in here, so the desktop tests can run it.

#include <cmath>

namespace steady {

constexpr float kFast = 0.5f;    // a moving CV: settles in a few 1 ms scans
constexpr float kSlow = 0.04f;   // a resting one: ~25 ms, about a quarter of the noise left

// One scan. Differences up to `quiet` count as noise; from there to 3 x quiet the smoothing opens up.
inline float smooth(float y, float x, float quiet) {
    const float d = std::fabs(x - y) / quiet;
    const float open = d <= 1.f ? 0.f : d >= 3.f ? 1.f : (d - 1.f) * 0.5f;
    return y + (x - y) * (kSlow + (kFast - kSlow) * open);
}

// Follows x but ignores wobbles within +-band, so a value resting between two steps picks one and stays there.
inline float hold(float y, float x, float band) { return x > y + band ? x - band : x < y - band ? x + band : y; }

}  // namespace steady
