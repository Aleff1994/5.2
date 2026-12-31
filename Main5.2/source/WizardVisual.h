#pragma once

namespace WizardVisual
{
    // Smoothstep over the client's fractional animation ticks.
    inline float Ramp(float progress)
    {
        if (progress <= 0.f) return 0.f;
        if (progress >= 1.f) return 1.f;
        return progress * progress * (3.f - 2.f * progress);
    }
}
