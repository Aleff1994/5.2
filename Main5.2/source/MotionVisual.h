#pragma once
#include <cmath>
namespace MotionVisual
{
    // Cross-fade only the first transition between two actions.
    inline float Transition(float t)
    {
        return t * t * (3.f - 2.f * t);
    }

    // Limit smoothing to continuous trail samples, never bridge a teleport.
    inline void Sample(const float (*path)[3], int index, int count, float* point)
    {
        const float* here = path[index];
        for (int axis = 0; axis < 3; ++axis) point[axis] = here[axis];
        if (index == 0 || index + 1 == count) return;
        const float* left = path[index - 1];
        const float* right = path[index + 1];
        for (int axis = 0; axis < 3; ++axis)
            if (fabsf(left[axis] - here[axis]) > 96.f || fabsf(right[axis] - here[axis]) > 96.f) return;
        for (int axis = 0; axis < 3; ++axis)
            point[axis] += 0.1875f * ((left[axis] - here[axis]) + (right[axis] - here[axis]));
    }

    // Fraction of the previous frame for the same 5 ms visual response at 60 and 120.
    inline float ParticleWeight(double seconds)
    {
        if (!(seconds > 0.0)) return 0.f;
        return seconds < .00625 ? .8f : static_cast<float>(.005 / seconds);
    }

    // Normalized linear blend is accurate for tiny rotations. Other bones use SLERP.
    inline bool SmallRotation(const float* a, const float* b, float t, float* result)
    {
        const float dot = a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3];
        if (fabsf(dot) < .9995f || fabsf(dot) > 1.0001f) return false;
        const float sign = dot < 0.f ? -1.f : 1.f;
        float lengthSq = 0.f;
        for (int k = 0; k < 4; ++k)
        {
            result[k] = a[k] + (sign * b[k] - a[k]) * t;
            lengthSq += result[k] * result[k];
        }
        const float invLength = 1.f / sqrtf(lengthSq);
        for (int k = 0; k < 4; ++k) result[k] *= invLength;
        return true;
    }
}
