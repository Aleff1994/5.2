#pragma once

#include <chrono>
#include <cstdio>

namespace FrameCostProfile
{
    // Timings from the same client thread, outside the measured scene work.
    struct Pacing
    {
        std::chrono::steady_clock::time_point workEnd{};
        double preWaitMs = 0.0;
        double waitMs = 0.0;
        double wakeLateMs = 0.0;
        double afterWaitMs = 0.0;
        std::chrono::steady_clock::time_point waitEnd{};
        double sceneTailMs = 0.0;
        double messagePumpMs = 0.0;
        double protocolMs = 0.0;
        double heartbeatMs = 0.0;
        unsigned messages = 0;
    };

    inline Pacing& Timing()
    {
        static Pacing timing;
        return timing;
    }

    struct Sample
    {
        double work, update, characters, terrain, drawEffects, updateJoints, interfaceMs, present;
        double terrainOnly, objectsOnly, effectShadows, boids;
    };

    struct Window
    {
        Sample previous{};
        int world = -1;
        unsigned long start = 0;
        unsigned long lastSpike = 0;
        unsigned frames = 0;
        double sum[12]{};
        double peak[12]{};
    };

    inline Window& Get()
    {
        static Window window;
        return window;
    }

    inline void RecordWork(unsigned long now, unsigned long pid, int world, const Sample& sample)
    {
        auto& window = Get();
        if (window.world != world)
        {
            window = Window{};
            window.world = world;
            window.start = now;
        }
        window.previous = sample;
        if (window.frames == 0)
            window.start = now;

        const double values[] = { sample.work, sample.update, sample.characters, sample.terrain,
            sample.drawEffects, sample.updateJoints, sample.interfaceMs, sample.present,
            sample.terrainOnly, sample.objectsOnly, sample.effectShadows, sample.boids };
        ++window.frames;
        for (unsigned i = 0; i < 12; ++i)
        {
            window.sum[i] += values[i];
            if (values[i] > window.peak[i])
                window.peak[i] = values[i];
        }
        if (now - window.start < 5000)
            return;

        if (FILE* log = std::fopen("FrameStages.log", "a"))
        {
            const char* names[] = { "Work", "Update", "Characters", "TerrainObjects", "DrawEffects",
                "UpdateJoints", "Interface", "Present", "TerrainOnly", "ObjectsOnly", "EffectShadows", "Boids" };
            std::fprintf(log, "Time=%lu PID=%lu World=%d Frames=%u", now, pid, world, window.frames);
            for (unsigned i = 0; i < 12; ++i)
                std::fprintf(log, " %sAvgMs=%.2f %sPeakMs=%.2f", names[i], window.sum[i] / window.frames, names[i], window.peak[i]);
            std::fputc('\n', log);
            std::fclose(log);
        }
        window.frames = 0;
        for (unsigned i = 0; i < 12; ++i)
            window.sum[i] = window.peak[i] = 0.0;
    }

    inline void RecordGap(unsigned long now, unsigned long pid, int world, double interval, double budget)
    {
        auto& window = Get();
        if (window.world != world || interval < 1.5 * budget ||
            (window.lastSpike && now - window.lastSpike < 1000))
            return;

        window.lastSpike = now;
        const auto& sample = window.previous;
        if (FILE* log = std::fopen("FrameSpikes.log", "a"))
        {
            std::fprintf(log, "Time=%lu PID=%lu World=%d IntervalMs=%.2f BudgetMs=%.2f PreviousWorkMs=%.2f OutsideMeasuredWorkMs=%.2f UpdateMs=%.2f OtherWorkMs=%.2f CharactersMs=%.2f TerrainObjectsMs=%.2f DrawEffectsMs=%.2f UpdateJointsMs=%.2f InterfaceMs=%.2f PresentMs=%.2f TerrainOnlyMs=%.2f ObjectsOnlyMs=%.2f EffectShadowsMs=%.2f BoidsMs=%.2f PreWaitMs=%.2f PacingWaitMs=%.2f WakeLateMs=%.2f AfterWaitMs=%.2f SceneTailMs=%.2f MessagePumpMs=%.2f Messages=%u ProtocolMs=%.2f HeartbeatMs=%.2f\n",
                now, pid, world, interval, budget, sample.work, interval > sample.work ? interval - sample.work : 0.0,
                sample.update, sample.work - sample.update - sample.characters - sample.terrain - sample.drawEffects - sample.interfaceMs - sample.present,
                sample.characters, sample.terrain, sample.drawEffects, sample.updateJoints, sample.interfaceMs, sample.present,
                sample.terrainOnly, sample.objectsOnly, sample.effectShadows, sample.boids, Timing().preWaitMs, Timing().waitMs, Timing().wakeLateMs, Timing().afterWaitMs,
                Timing().sceneTailMs, Timing().messagePumpMs, Timing().messages, Timing().protocolMs, Timing().heartbeatMs);
            std::fclose(log);
        }
    }
}
