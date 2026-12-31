#pragma once
#include <cstdint>

// Unsigned subtraction also handles the Windows tick counter wrapping.
class HeartbeatSchedule {
    std::uint32_t last = 0;
    bool sent = false;
public:
    void Reset() { sent = false; }
    void Record(std::uint32_t now) { last = now; sent = true; }
    bool Due(std::uint32_t now) const { return !sent || std::uint32_t(now - last) >= 20000u; }
};
