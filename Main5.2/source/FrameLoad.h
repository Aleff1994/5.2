#pragma once

// Measure the cost of rendering and updates, without including the frame limiter.
// Make decisions at most four times per second; never feed LOD into simulation.
namespace FrameLoad
{
    struct Controller
    {
        int level = 0;
        int world = -1, limit = 0;
        unsigned frames = 0, good = 0;
        double sum = 0;

        void Observe(int map, int fps, double workMs)
        {
            if (world != map || limit != fps)
            {
                *this = Controller{};
                world = map;
                limit = fps;
            }
            if ((fps != 60 && fps != 120) || map < 0 || !(workMs > 0.0)) return;
            const double cost = workMs * fps * .001;
            sum += cost < 2.0 ? cost : 2.0;
            if (++frames < static_cast<unsigned>(fps / 4)) return;
            const double ratio = sum / frames;
            frames = 0;
            sum = 0;
            if (ratio > 1.03)
            {
                if (level < 2) ++level;
                good = 0;
            }
            else if (ratio < .87 && level > 0)
            {
                if (++good == 4) { --level; good = 0; }
            }
            else good = 0;
        }
    };

    inline Controller& Current()
    {
        static Controller state;
        return state;
    }
    inline int Level() { return Current().level; }
}
