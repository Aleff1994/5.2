#pragma once
#include <cmath>

namespace GroundItemLabel
{
    // Shared by the drop renderer and the existing one-pixel HUD stroke.
    inline bool& BlackStroke()
    {
        static bool active = false;
        return active;
    }

    inline bool& StrongStroke()
    {
        static bool strong = false;
        return strong;
    }

    enum { Segments = 64 };
    struct Fade
    {
        float opacity[Segments + 1];
        Fade()
        {
            for (int i = 0; i <= Segments; ++i)
            {
                const float t = float(i) / Segments;
                opacity[i] = (80.f / 255.f) * std::pow(1.f - std::fabs(2.f*t - 1.f), 0.6f);
            }
        }
    };

    // RenderTextClipped, Projection2 and MouseRenderX/Y already use viewport
    // pixels. Only the additional padding and height need the 1024x768 scale.
    inline void DrawBand(float x, float y, float textWidth, float sx, float sy, float screenHeight)
    {
        static const Fade fade;
        const float width = textWidth + 34.f * sx / 1.6f;
        const float half = 6.5f * sy / 1.6f;
        const float mid = screenHeight - y;
        glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glShadeModel(GL_SMOOTH);
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= Segments; ++i)
        {
            const float px = x + (float(i)/Segments - .5f) * width;
            glColor4f(5.f/255.f, 5.f/255.f, 10.f/255.f, fade.opacity[i]);
            glVertex2f(px, mid - half);
            glVertex2f(px, mid + half);
        }
        glEnd();
        glPopAttrib();
    }
}
