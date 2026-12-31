#pragma once
#include "HorseQuake.h"

// One instance owned by GOBoid.cpp. Separate from the horse's push detection.
namespace BlastGround
{
    using namespace HorseQuake;
    static Impact hits[4] = {};
    static unsigned nextSlot = 0;

    static bool Enabled()
    {
        static const bool enabled = GetPrivateProfileIntA("WorldVisual", "BlastGroundImpact", 1, ".\\config.ini") != 0;
        return enabled && Hero && g_pOption && g_pOption->GetRenderEffect() && g_pOption->IsSkillEffectsEnabled();
    }

    static bool Nearby(const Point& p)
    {
        const float dx = Hero->Object.Position[0] - p.x;
        const float dy = Hero->Object.Position[1] - p.y;
        return dx*dx + dy*dy <= 1600.f * 1600.f;
    }

    static void Hit(const float* position)
    {
        Point p;
        if (!Enabled() || !Ground(position[0], position[1], p) ||
            !Nearby(p) || fabsf(p.z - position[2]) > 100.f) return;

        const DWORD now = GetTickCount();
        Impact& e = hits[nextSlot % _countof(hits)];
        // Each cast has two meteors. Keep their individual landings, cap mass casts.
        if (e.live && e.map == World && now - e.born < 320u) return;
        ++nextSlot;
        e.center = p;
        e.map = World;
        e.born = now;
        e.seed = now ^ unsigned(p.x)*571u ^ unsigned(p.y)*397u ^ nextSlot;
        e.lines = e.rocks = 0;
        const Soil soil = MaterialAt(p).kind;
        if (soil != Soil::Water)
        {
            // Short, terrain-following seams that stop at cliffs and water edges.
            const int arms = soil == Soil::Turf ? 4 : 9;
            for (int arm = 0; arm < arms; ++arm)
            {
                const unsigned id = e.seed + arm * 317u;
                const float angle = (arm + Random01(id)*.65f) * 6.2831853f / arms;
                Point a = p;
                for (int j = 0; j < 5; ++j)
                {
                    const float phi = angle + .75f*(Random01(id + 2*j + 1) - .5f);
                    const float length = 17.f + 14.f*Random01(id + 2*j + 2);
                    Point b;
                    if (!Ground(a.x+length*cosf(phi), a.y+length*sinf(phi), b) ||
                        fabsf(b.z-a.z)>16.f || MaterialAt(b).kind != soil) break;
                    e.cracks[e.lines++] = {a, b, j*.027f, (soil==Soil::Turf ? 1.5f : 3.6f)*(1.f-.18f*j)};
                    a = b;
                }
            }
        }

        // Capture the endpoints once. No object references or particle allocations.
        for (int j=0; j<24; ++j)
        {
            const unsigned id=e.seed + j*83u;
            const float a=(j+Random01(id))*.26179939f;
            const float start=16.f+Random01(id+1)*48.f, end=80.f+Random01(id+2)*136.f;
            Chip c={};
            if (!Ground(p.x+cosf(a)*start,p.y+sinf(a)*start,c.a) ||
                !Ground(p.x+cosf(a)*end,p.y+sinf(a)*end,c.b) ||
                fabsf(c.a.z-p.z)>18.f || fabsf(c.b.z-c.a.z)>30.f) continue;
            if ((MaterialAt(c.a).kind==Soil::Water) != (soil==Soil::Water)) continue;
            c.start=.016f+Random01(id+3)*.075f;
            c.size=2.4f+Random01(id+4)*8.f;
            c.height=25.f+Random01(id+5)*112.f;
            c.angle=a;
            c.seed=id;
            e.debris[e.rocks++]=c;
        }
        e.live=true;
    }

    // Submitted in the same untextured batch as the terrain marks.
    static void Wave(const Impact& e, float t, bool water)
    {
        if (t>.96f) return;
        const float front=1.f-(1.f-Smooth(t/.86f))*(1.f-Smooth(t/.86f));
        const float opacity=Smooth(t*22.f)*(1.f-Smooth(t/.96f));
        const float radius=24.f+210.f*front;
        for (int j=0; j<24; ++j)
        {
            const unsigned id=e.seed+unsigned(j)*293u;
            const float a=(j+.45f*Random01(id))*.26179939f;
            const float r=radius*(.89f+.20f*Random01(id+1));
            Point p;
            if (!Ground(e.center.x+cosf(a)*r, e.center.y+sinf(a)*r,p) ||
                fabsf(p.z-e.center.z)>38.f) continue;
            const Surface& m=MaterialAt(p);
            if ((m.kind==Soil::Water)!=water) continue;
            const float size=(17.f+Random01(id+2)*20.f)*(1.f+.68f*front);
            const float lift=(10.f+Random01(id+3)*36.f)*m.loft;
            if (water)
            {
                Puff(p,size,3.f,m.dust,.52f*opacity,id);
                p.z+=4.f*front*(1.f-front)*lift;
                Puff(p,9.f,6.f,{.79f,.94f,1.f},.77f*opacity,id+3);
            }
            else
            {
                Puff(p,size,2.f,{.14f,.10f,.065f},.32f*opacity,id);
                p.z+=front*lift;
                Puff(p,size,6.f+lift,m.dust,.62f*m.opacity*opacity,id+7);
            }
        }
    }

    static void Draw()
    {
        const DWORD now=GetTickCount();
        bool active=false;
        for (Impact& e : hits)
        {
            if (!e.live) continue;
            const float t=(now-e.born)*.001f;
            if (e.map!=World || t>=2.1f || !Enabled()) { e.live=false; continue; }
            if (!Nearby(e.center)) continue;
            if (!active) { BeginPass(); active=true; }
            const bool water=MaterialAt(e.center).kind==Soil::Water;
            glBegin(GL_TRIANGLES);
            GroundPass(e,t);
            Wave(e,t,water);
            glEnd();
            if (water) continue;
            if (t<1.28f && e.rocks>0)
            {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D,Bitmaps[BITMAP_MAPTILE+2].TextureNumber);
                glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
                glDepthMask(GL_TRUE);
                glBegin(GL_TRIANGLES);
                Fragments(e,t);
                glEnd();
                glDepthMask(GL_FALSE);
                glDisable(GL_TEXTURE_2D);
            }
        }
        if (active) glPopAttrib();
    }
}
