#pragma once

namespace ClientFrameRate
{
    constexpr int limits[] = { 25, 30, 60, 120, 240 };
    constexpr int count = sizeof(limits) / sizeof(limits[0]);
    inline int Index(int limit)
    {
        for (int i = 0; i < count; ++i)
            if (limits[i] == limit) return i;
        return 2; // 60 when the saved value has no menu entry
    }

    // Existing LOD thresholds use a 60 Hz scale. Keep target selection out
    // of animation, cooldown, hit detection and network timing.
    inline float DetailRate(float actual, int limit)
    {
        return limit == 120 ? actual * 0.5f : actual;
    }

    float DetailRate(float actual);

    class SkillElapsed
    {
        double remainder = 0.0;
    public:
        int Consume(double ms)
        {
            if (!(ms > 0.0)) return 0;
            // No active delay can outlast a full day spent suspended.
            if (ms >= 86400000.0) { remainder = 0.0; return 86400000; }
            remainder += ms;
            const int whole = static_cast<int>(remainder);
            remainder -= whole;
            return whole;
        }
    };
}
