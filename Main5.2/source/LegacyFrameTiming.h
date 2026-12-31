#pragma once
#include <chrono>
#include <cmath>

namespace LegacyFrameTiming {
// Original simulation cadence: 25 Hz. Rendering must not round its delta.
inline double SpeedFactor(double milliseconds) {
    if (!std::isfinite(milliseconds) || milliseconds <= 0.0) return 0.25;
    return milliseconds >= 40.0 ? 1.0 : milliseconds / 40.0;
}
template<class Clock, class Duration>
inline bool ConsumeTick(std::chrono::time_point<Clock, Duration>& previous,
                        std::chrono::time_point<Clock, Duration> now) {
    const auto period = std::chrono::duration_cast<Duration>(std::chrono::milliseconds(40));
    if (now < previous) { previous = now; return false; }
    const auto elapsed = now - previous;
    if (elapsed < period) return false;
    // Keep fractional time; collapse a stall to one tick, never a burst.
    previous += period * (elapsed / period);
    return true;
}
}
