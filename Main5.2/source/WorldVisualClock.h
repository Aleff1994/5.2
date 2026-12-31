#pragma once

#include <chrono>

inline float WorldVisualTimeMs()
{
    // Float-based effect timers need elapsed time from client startup.
    using Clock = std::chrono::steady_clock;
    static const auto start = Clock::now();
    return std::chrono::duration<float, std::milli>(Clock::now() - start).count();
}
