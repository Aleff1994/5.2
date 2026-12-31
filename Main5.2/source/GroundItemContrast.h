#pragma once
#include <cmath>
#include <cstddef>

namespace GroundItemContrast
{
    // The source pixels are released after upload. Keep only the mean RGB
    // per floor material, sampled once during loading, not from the GPU.
    struct Color { float r, g, b; };
    struct Tile { Color color; bool ready; };
    inline Tile* Palette()
    {
        static Tile tiles[256] = {};
        return tiles;
    }

    inline void Remember(unsigned layer, const unsigned char* pixels, size_t bytes,
                         unsigned stride, unsigned width, unsigned height, unsigned channels)
    {
        if (layer >= 256) return;
        Tile& tile = Palette()[layer];
        tile.ready = false;
        if (!pixels || (channels != 3 && channels != 4) || !width || !height ||
            width > stride || height > bytes / channels / stride) return;

        Color sum = {};
        unsigned weight = 0;
        for (unsigned row = 0; row < 16; ++row)
        {
            const size_t y = (2*row+1)*height/32;
            for (unsigned col = 0; col < 16; ++col)
            {
                const size_t x = (2*col+1)*width/32;
                const unsigned char* p = pixels + (y*stride+x)*channels;
                const unsigned a = channels == 4 ? p[3] : 255;
                sum.r += p[0]*a;
                sum.g += p[1]*a;
                sum.b += p[2]*a;
                weight += a;
            }
        }
        if (weight)
        {
            tile.color = {sum.r/weight, sum.g/weight, sum.b/weight};
            tile.ready = true;
        }
    }

    inline bool Similar(Color text, Color floor)
    {
        // Allow snow or sand to differ in brightness, but distinguish
        // saturated hues of comparable brightness (e.g. green on snow).
        const float r = text.r - floor.r, g = text.g - floor.g, b = text.b - floor.b;
        const float light = .2126f*r + .7152f*g + .0722f*b;
        const float hue = std::fabs(r-g) + std::fabs(b-g);
        if (std::fabs(light) > 105.f) return false;
        if (hue <= 165.f) return true;

        // Saturated excellent green and muted grass can still have the same hue.
        const float tx = text.r-text.g, ty = text.b-text.g;
        const float fx = floor.r-floor.g, fy = floor.b-floor.g;
        const float dot = tx*fx+ty*fy;
        const float floorChroma = fx*fx+fy*fy;
        return floorChroma >= 32.f*32.f && dot > 0.f &&
               dot*dot >= .88f*(tx*tx+ty*ty)*floorChroma;
    }

    inline bool NeedsStroke(Color text, unsigned base, unsigned overlay, float alpha, const float* light)
    {
        if (base >= 256 || overlay >= 256) return false;
        const Tile& a = Palette()[base];
        const Tile& b = Palette()[overlay];
        if (overlay == 255 || !b.ready) alpha = 0.f;
        if (!a.ready && alpha < 1.f) return false;
        const float k = 1.f-alpha;
        const Color floor = {
            (a.color.r*k + b.color.r*alpha)*light[0],
            (a.color.g*k + b.color.g*alpha)*light[1],
            (a.color.b*k + b.color.b*alpha)*light[2]
        };
        return Similar(text, floor);
    }
}
