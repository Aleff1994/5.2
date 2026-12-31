#pragma once

// Match the fixed-function bitmap pass: x/y are already scaled screen pixels.
// No new textures or edits to the item's actual model or stat lines.
namespace Look2ItemCard
{
    inline float Slot(float headerHeight, float scaleX)
    {
        return (std::min)(headerHeight - 2.0f, 40.f * scaleX);
    }

    inline bool Fits(float available, float height, float title, float width,
                     float titleHeight, float sx, float sy)
    {
        return sx > 0 && sy > 0 && title > 0 && titleHeight > 0 &&
            height >= (std::max)(24.f, titleHeight + 8.f) &&
            title + Slot(height,sx) + 32.f <= width &&
            width + 1.f <= available;
    }

    inline void Frame(float x, float y, float w, float h, float header, float slot)
    {
        if (w < 28.f || h < 18.f) return;
        glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

        // Coalesce the whole frame, including the corner inlays, in one batch.
        const float top = WindowHeight - y;
        const auto rect = [=](float left, float offset, float width, float height, unsigned color, float alpha=1.f)
        {
            const float xx=x+left, yy=top-offset;
            glColor4ub((color>>16)&255, (color>>8)&255, color&255, (GLubyte)(alpha*255));
            glVertex2f(xx,yy); glVertex2f(xx+width,yy);
            glVertex2f(xx+width,yy-height); glVertex2f(xx,yy-height);
        };
        glBegin(GL_QUADS);
        rect(2,3,w,h,0x010408,.48f);
        rect(0,0,w,h,0x08090c);
        rect(1,1,w-2,h-2,0x95846b);
        rect(2,2,w-4,h-4,0x29313a);
        rect(3,3,w-6,h-6,0x10151c);
        rect(4,4,w-8,h-8,0x080b10);
        rect(7,5,w-14,1,0x4c4338);
        if (header>0.f && slot>0.f)
        {
            const float bottom=header+4.f;
            rect(5,6,w-10,bottom-6,0x1d1d21);
            rect(5,6,w-10,(bottom-6)*.45f,0x27272b);
            rect(8,8,slot,slot,0x756347);
            rect(9,9,slot-2,slot-2,0x090d14);
            rect(8,bottom+5,w-16,1,0x896b38);
            rect(w*.5f-16,bottom+5,32,1,0xe5c582);
        }
        for(int i=0;i<4;++i)
        {
            const float a=(i&1)?w-3:3, b=(i&2)?h-3:3;
            const float dx=(i&1)?-1.f:1.f, dy=(i&2)?-1.f:1.f;
            rect(a,b,12*dx,2*dy,0xb79251);
            rect(a,b,2*dx,12*dy,0xb79251);
            rect(a+dx,b+dy,3*dx,3*dy,0xffdda0);
        }
        glEnd();
        glPopAttrib();
    }
}
