#pragma once

namespace SkillTrailTime
{
    // Preserve the 60 Hz ribbon length even when frame times fluctuate.
    // The renderer still draws the same number of quads per ribbon.
    struct Row { float corner[4][3]; };
    inline Row Blend(const Row& a, const Row& b, float t)
    {
        Row result;
        for (int v = 0; v < 4; ++v)
            for (int axis = 0; axis < 3; ++axis)
                result.corner[v][axis] = a.corner[v][axis] +
                    (b.corner[v][axis] - a.corner[v][axis]) * t;
        return result;
    }

    struct History
    {
        static constexpr int Capacity = 30;
        Row samples[Capacity], previous;
        int newest, count;
        double fraction;

        void Reset() { count = 0; }

        int Update(float (*tails)[4][3], int limit, const float* anchor, double seconds)
        {
            Row tip;
            for (int v = 0; v < 4; ++v)
                for (int axis = 0; axis < 3; ++axis)
                    tip.corner[v][axis] = tails[0][v][axis] - (anchor ? anchor[axis] : 0.f);

            if (!count)
            {
                samples[0] = previous = tip;
                newest = 0;
                count = 1;
                fraction = 0.;
                return 0;
            }
            if (limit > Capacity) limit = Capacity;
            const double step = seconds > 0. && seconds <= .04 ? seconds * 60. : 1.;
            const double elapsed = fraction + step;
            const int crossed = static_cast<int>(elapsed + 1.e-7);
            for (int tick = 1; tick <= crossed; ++tick)
            {
                const double weight = (tick - fraction) / step;
                newest = (newest + 1) % Capacity;
                samples[newest] = Blend(previous, tip, float(weight > 1. ? 1. : weight));
                if (count < Capacity) ++count;
            }
            fraction = elapsed > crossed ? elapsed - crossed : 0.;
            previous = tip;
            const int available = count - 1 + (fraction > 0. ? 1 : 0);
            const int segments = available < limit - 1 ? available : limit - 1;
            for (int j = 1; j <= segments; ++j)
            {
                const int older = (newest + Capacity - j) % Capacity;
                const int newer = (older + 1) % Capacity;
                const Row row = j < count ? Blend(samples[older], samples[newer], float(fraction))
                                          : samples[newer];
                for (int v = 0; v < 4; ++v)
                    for (int axis = 0; axis < 3; ++axis)
                        tails[j][v][axis] = row.corner[v][axis] + (anchor ? anchor[axis] : 0.f);
            }
            return segments;
        }
    };
}
