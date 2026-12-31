#pragma once
#include <xmmintrin.h>
#include "NaturalSurfaceLight.h"

namespace MeshLight4
{
    inline __m128 RotateAxis(const float* axis, __m128 x, __m128 y, __m128 z)
    {
        const __m128 xy = _mm_add_ps(_mm_mul_ps(x, _mm_set1_ps(axis[0])),
                                     _mm_mul_ps(y, _mm_set1_ps(axis[1])));
        return _mm_add_ps(xy, _mm_mul_ps(z, _mm_set1_ps(axis[2])));
    }

    // Batch adjacent normals attached to the same bone. No alignment or
    // padding assumptions about the mesh, and no fourth component reads.
    template<class Normal>
    inline int Transform(const Normal* input, int count, const float (*bones)[3][4],
                         float (*output)[3], float* intensity, const float* light, bool natural)
    {
        int i = 0;
        const __m128 zero = _mm_setzero_ps(), one = _mm_set1_ps(1.f);
        const __m128 half = _mm_set1_ps(.5f);
        for (; i + 4 <= count; i += 4)
        {
            const Normal* n = input + i;
            const int node = n[0].Node;
            if (node != n[1].Node || node != n[2].Node || node != n[3].Node)
            {
                // A bone boundary can occur anywhere in the mesh.
                for (int k = 0; k < 4; ++k)
                {
                    const float* p = n[k].Normal;
                    const auto& matrix = bones[n[k].Node];
                    float* dest = output[i+k];
                    for (int a = 0; a < 3; ++a)
                        dest[a] = p[0]*matrix[a][0] + p[1]*matrix[a][1] + p[2]*matrix[a][2];
                    const float d = dest[0]*light[0] + dest[1]*light[1] + dest[2]*light[2];
                    float base = d*.8f + .4f;
                    if (base < .2f) base = .2f;
                    intensity[i+k] = natural ? NaturalSurfaceLight::Blend(base, d, dest[2]) : base;
                }
                continue;
            }
            const auto& matrix = bones[node];
            const __m128 x = _mm_set_ps(n[3].Normal[0], n[2].Normal[0], n[1].Normal[0], n[0].Normal[0]);
            const __m128 y = _mm_set_ps(n[3].Normal[1], n[2].Normal[1], n[1].Normal[1], n[0].Normal[1]);
            const __m128 z = _mm_set_ps(n[3].Normal[2], n[2].Normal[2], n[1].Normal[2], n[0].Normal[2]);
            __m128 rx = RotateAxis(matrix[0], x, y, z);
            __m128 ry = RotateAxis(matrix[1], x, y, z);
            __m128 rz = RotateAxis(matrix[2], x, y, z);
            const __m128 d = RotateAxis(light, rx, ry, rz);
            __m128 value = _mm_max_ps(_mm_set1_ps(.2f), _mm_add_ps(_mm_mul_ps(d, _mm_set1_ps(.8f)), _mm_set1_ps(.4f)));
            if (natural)
            {
                const __m128 sky = _mm_min_ps(one, _mm_max_ps(zero, _mm_add_ps(_mm_mul_ps(rz, half), half)));
                const __m128 sun = _mm_min_ps(one, _mm_max_ps(zero, d));
                const __m128 fill = _mm_add_ps(_mm_set1_ps(.30f), _mm_mul_ps(_mm_set1_ps(.12f), sky));
                const __m128 lit = _mm_add_ps(fill, _mm_mul_ps(_mm_set1_ps(.66f), sun));
                value = _mm_add_ps(_mm_mul_ps(value, _mm_set1_ps(.65f)), _mm_mul_ps(lit, _mm_set1_ps(.35f)));
            }
            _mm_storeu_ps(intensity+i, value);
            __m128 pad = zero;
            _MM_TRANSPOSE4_PS(rx, ry, rz, pad);
            const __m128 rows[] = {rx, ry, rz, pad};
            for (int k = 0; k < 4; ++k)
            {
                _mm_store_ss(&output[i+k][0], rows[k]);
                _mm_store_ss(&output[i+k][1], _mm_shuffle_ps(rows[k],rows[k],_MM_SHUFFLE(1,1,1,1)));
                _mm_store_ss(&output[i+k][2], _mm_shuffle_ps(rows[k],rows[k],_MM_SHUFFLE(2,2,2,2)));
            }
        }
        return i;
    }
}
