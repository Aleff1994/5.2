#pragma once

// Owned by GOBoid.cpp. Capture ground geometry once, never keep a viewport pointer.
namespace HorseQuake
{
    struct Point { float x, y, z; };
    struct Color { float r, g, b; };
    struct Seam { Point a, b; float start, width; };
    struct Chip { Point a, b; float start, size, height, angle; unsigned seed; };
    struct Impact
    {
        bool live;
        int map;
        DWORD born;
        Point center;

        unsigned seed;
        int lines, rocks;
        Seam cracks[160];
        Chip debris[48];
    };
    static Impact pool[6] = {};
    static unsigned cursor = 0;

    static float Random01(unsigned x)
    {
        x ^= x>>16; x *= 0x7feb352du;
        x ^= x>>15; x *= 0x846ca68bu;
        x ^= x>>16;
        return (x & 65535u)/65535.f;
    }

    static float Smooth(float x)
    {
        x = (std::max)(0.f,(std::min)(1.f,x));
        return x*x*(3.f-2.f*x);
    }

    static bool Ground(float x,float y,Point& p)
    {
        if (!(x>=0 && y>=0 && x<(TERRAIN_SIZE-1)*TERRAIN_SCALE && y<(TERRAIN_SIZE-1)*TERRAIN_SCALE)) return false;
        const int i=TERRAIN_INDEX_REPEAT(int(x/TERRAIN_SCALE),int(y/TERRAIN_SCALE));
        if (TerrainWall[i] & TW_NOGROUND) return false;

        p={x,y,RequestTerrainHeight(x,y)+2.f};
        return true;
    }

    enum class Soil { Sand, Snow, Turf, Stone, Earth, Water };
    struct Surface
    {
        Soil kind;
        Color dust, chips;
        float opacity, loft;
    };

    static const Surface& MaterialAt(const Point& p)
    {
        static const Surface sand={Soil::Sand,{.91f,.69f,.43f},{.88f,.73f,.53f},1.f,.66f};
        static const Surface snow={Soil::Snow,{.86f,.93f,1.f},{.78f,.9f,1.f},.93f,1.36f};
        static const Surface paving={Soil::Stone,{.59f,.57f,.53f},{.76f,.74f,.72f},.39f,.43f};
        static const Surface turf={Soil::Turf,{.46f,.41f,.23f},{.56f,.50f,.32f},.56f,.78f};
        static const Surface earth={Soil::Earth,{.57f,.44f,.31f},{.76f,.69f,.60f},.72f,.88f};
        // Only called for a valid surface in the current world. Get the dominant
        // painted layer at this position, including the secondary layer on paths.
        const int i=TERRAIN_INDEX_REPEAT(int(p.x/TERRAIN_SCALE),int(p.y/TERRAIN_SCALE));
        const int tile=TerrainMappingLayer2[i]!=255 && TerrainMappingAlpha[i]>.5f ? TerrainMappingLayer2[i] : TerrainMappingLayer1[i];
        static const Surface water={Soil::Water,{.38f,.75f,.94f},{.46f,.52f,.59f},.12f,1.1f};
        if (tile==5 || (TerrainWall[i] & TW_WATER) || (World==WD_0LORENCIA && IsLorenciaRainPuddle(p.x,p.y))) return water;
        if (World==WD_2DEVIAS)
            return (tile==0 || tile==1 || tile==7) ? snow : paving;
        if (World==WD_8TARKAN && (tile<=4 || (tile>=7 && tile<=10)))
            return sand;
        if ((World==WD_0LORENCIA || World==WD_3NORIA) && (tile==0 || tile==1))
            return turf;
        if (tile==3 || (tile>=7 && tile<=10)) return paving;
        return earth;
    }


    static bool Trigger(float x,float y,float z)
    {
        Point p;
        if (!Ground(x,y,p) || fabsf(z-p.z)>100.f) return false;
        const DWORD tick=GetTickCount();
        Impact& e=pool[cursor++ % _countof(pool)];
        e.live=true;
        e.map=World;
        e.born=tick;
        e.center=p;
        e.seed=tick ^ unsigned(x)*571u ^ unsigned(y)*397u;

        e.lines=e.rocks=0;
        for (int arm=0;arm<10;arm++)
        {
            unsigned seed=e.seed+arm*371u;
            const float dir=.62831853f*arm+.38f*Random01(seed);
            Point a=p;
            if (MaterialAt(a).kind==Soil::Water) break;
            const int steps=9+int(4.f*Random01(seed+1));
            for (int k=0;k<steps;k++)
            {
                const unsigned s=seed+k*17;
                const float yaw=dir+1.23f*(Random01(s+2)-.5f);
                const float stride=21.f+12.f*Random01(s+3);
                Point b;
                if (!Ground(a.x+cosf(yaw)*stride,a.y+sinf(yaw)*stride,b) || fabsf(b.z-a.z)>18.f || MaterialAt(b).kind==Soil::Water) break;
                const float w=(3.f+3.8f*Random01(s+4))*(1.f-.79f*k/steps);
                const float delay=.035f+k*.024f;
                e.cracks[e.lines++]={a,b,delay,w};
                // At most 13 primary segments and three short branches per arm.
                if (k%4==2)
                {
                    const float fork=yaw+(Random01(s+5)>.5f ? 1.1f : -1.1f);
                    Point tip;
                    if (Ground(a.x+cosf(fork)*33.f,a.y+sinf(fork)*33.f,tip) && fabsf(tip.z-a.z)<15.f && MaterialAt(tip).kind!=Soil::Water)
                        e.cracks[e.lines++]={a,tip,delay+.018f,w*.46f};
                }
                a=b;
            }
        }
        for (int i=0;i<48;i++)
        {
            const bool slab=i<12;
            const unsigned s=e.seed+i*83u;
            // Pair nearby plates along a fault rather than a regular circle.
            const float angle=slab ? (i/2+Random01(e.seed+unsigned(i/2)*371u)*.34f)*1.04719755f
                + (i%2)*.14f : (i+Random01(s))*.174533f;
            const float dx=cosf(angle),dy=sinf(angle);
            const float r=slab ? 106.f+100.f*(i%2)+25.f*Random01(s+1) : 39.f+171.f*Random01(s+1);
            const float end=r+(slab ? 1.f+4.f*Random01(s+2) : 40.f+131.f*Random01(s+2));
            Chip f={};
            if (!Ground(x+dx*r,y+dy*r,f.a) || !Ground(x+dx*end,y+dy*end,f.b) ||
                fabsf(f.a.z-p.z)>50.f || fabsf(f.b.z-f.a.z)>26.f) continue;
            f.start=.066f+r*.00076f+.023f*Random01(s+3);
            f.size=slab ? 40.f+16.f*Random01(s+4) : 2.4f+7.4f*Random01(s+4);
            f.height=slab ? (i%2 ? 29.f : 67.f)+34.f*Random01(s+5) : 22.f+86.f*Random01(s+5);
            f.angle=angle;
            f.seed=s;
            e.debris[e.rocks++]=f;
        }
        return e.lines!=0 || e.rocks!=0;
    }

    static void Tint(Color c,float opacity,float brightness=1.f)
    {
        glColor4f(c.r*brightness,c.g*brightness,c.b*brightness,opacity);
    }
    static void Vertex(Point p) { glVertex3f(p.x,p.y,p.z); }

    static void Ribbon(const Seam& b,float shift,float width,Color color,float opacity)
    {
        const float dx=b.b.x-b.a.x,dy=b.b.y-b.a.y;
        const float length=sqrtf(dx*dx+dy*dy);
        const float u=-dy/length,v=dx/length;
        const float l=shift-width,r=shift+width;
        const Point a={b.a.x+l*u,b.a.y+l*v,b.a.z}, c={b.b.x+l*u,b.b.y+l*v,b.b.z};
        const Point d={b.a.x+r*u,b.a.y+r*v,b.a.z}, f={b.b.x+r*u,b.b.y+r*v,b.b.z};
        Tint(color,opacity);
        Vertex(a); Vertex(c); Vertex(f);
        Vertex(f); Vertex(d); Vertex(a);
    }

    static void Puff(Point p,float w,float h,Color c,float alpha,unsigned seed)
    {
        if (alpha<.006f) return;
        for (int i=0;i<8;i++)
        {
            const float a=i*.78539816f,b=(i+1)*.78539816f;
            const float r=w*(.76f+.46f*Random01(seed+i));
            const float s=w*(.76f+.46f*Random01(seed+(i+1)%8));
            Tint(c,alpha);
            glVertex3f(p.x,p.y,p.z+h);
            Tint(c,0.f);
            glVertex3f(p.x+r*cosf(a),p.y+r*sinf(a),p.z);
            glVertex3f(p.x+s*cosf(b),p.y+s*sinf(b),p.z);
        }
    }

    // Owner is an identity token only, never dereferenced after the cast.
    struct Pull
    {
        const void* owner;
        int world;
        DWORD refreshed;
        float phase;
        Point center;
        unsigned seed;
    };
    static Pull pulls[6]={};
    static unsigned nextPull=0;

    static void StopPull(const void* owner)
    {
        for (Pull& v:pulls)
            if (v.owner==owner) v.owner=nullptr;
    }

    static void Charge(const void* owner,const float* position,float phase)
    {
        Point origin;
        if (!owner || !Ground(position[0],position[1],origin) || fabsf(position[2]-origin.z)>100.f)
        {
            StopPull(owner);
            return;
        }
        const DWORD now=GetTickCount();
        Pull* slot=nullptr;
        for (Pull& v:pulls)
        {
            if (v.owner==owner) { slot=&v; break; }
            if (!slot && (!v.owner || v.world!=World || now-v.refreshed>180u)) slot=&v;
        }
        if (!slot) slot=&pulls[nextPull++ % _countof(pulls)];
        if (slot->owner!=owner || slot->world!=World || phase<slot->phase || now-slot->refreshed>180u)
            slot->seed=now ^ unsigned(position[0])*721u ^ unsigned(position[1])*313u;
        slot->owner=owner;
        slot->world=World;
        slot->center=origin;
        slot->refreshed=now;
        slot->phase=(std::max)(0.f,(std::min)(1.f,phase));
    }

    // Narrow low triangles stretch toward the hoof, with no angular rotation.
    static void Inhale(const Pull& v)
    {
        const float f=v.phase;
        const float force=Smooth(f*4.7f);
        if (force<=0.f) return;
        for (int arm=0;arm<18;++arm)
        {
            const unsigned seed=v.seed+arm*137u;
            const float heading=(arm+Random01(seed))*.34906585f;
            const float dx=cosf(heading),dy=sinf(heading);
            const float width=14.f+24.f*Random01(seed+2);
            const float extent=262.f+135.f*Random01(seed+5);
            const float clock=f*(.57f+1.08f*f)*(.84f+.41f*Random01(seed+7));
            const float gain=force*(.69f+.30f*Random01(seed+8));
            for (int k=0;k<16;k++)
            {
                const unsigned s=seed+221u*k;
                const float cycle=Random01(s+13)+clock;
                const float u=cycle-floorf(cycle);
                const float dist=19.f+extent*(1.f-u*u);
                const float across=width*(Random01(s+9)-.5f)*(.36f+1.18f*(1.f-u));
                Point p;
                if (!Ground(v.center.x+dx*dist-dy*across,v.center.y+dy*dist+dx*across,p) ||
                    fabsf(p.z-v.center.z)>46.f) continue;
                const Surface& m=MaterialAt(p);
                const float strength=gain*Smooth(u*5.f)*Smooth((1.f-u)*9.f);
                if (strength<.01f) continue;
                const float pulse=cycle*4.f+Random01(s+23);
                const float hop=pulse-floorf(pulse);
                const float lift=4.f*hop*(1.f-hop)*m.loft*(3.f+17.f*Random01(s+17));
                const float size=.78f+Random01(s+3)*1.86f;
                if (k%3==0)
                {
                    const float radius=width*(.45f+.38f*Random01(s+6));
                    Puff(p,radius,4.f+6.f*m.loft,m.dust,strength*m.opacity*.46f,s);
                }
                const float length=(3.f+u*13.f)*(.47f+.64f*Random01(s+31));
                p.z+=1.6f+lift;
                const bool leaf=m.kind==Soil::Turf && (k%3==0);
                Color grain=leaf ? Color{.46f,.56f,.19f} : m.dust;
                if (m.kind==Soil::Stone || k==1)
                {
                    Tint(m.chips,strength*.91f,.54f);
                    glVertex3f(p.x-size,p.y,p.z);
                    glVertex3f(p.x+size,p.y-size,p.z+size);
                    Tint(m.chips,strength*.87f,1.36f);
                    glVertex3f(p.x,p.y+size,p.z+size*1.5f);
                    continue;
                }
                const float w=leaf ? 2.85f : (m.kind==Soil::Snow ? 1.32f : .86f);
                Tint(grain,strength*.92f,1.18f);
                glVertex3f(p.x-dy*w,p.y+dx*w,p.z);
                glVertex3f(p.x+dy*w,p.y-dx*w,p.z+w);
                Tint(grain,0.f);
                glVertex3f(p.x+dx*length,p.y+dy*length,p.z+.36f*lift);
            }
        }
    }

    static void BeginPass()
    {
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glDisable(GL_LIGHTING);
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_TEXTURE_2D);
    }


    // Emit from the same contact and the same clock as each moving plate.
    static void EjectSurface(const Chip& f, float age)
    {
        const Surface& m=MaterialAt(f.a);
        const bool wet=m.kind==Soil::Water, grass=m.kind==Soil::Turf, snow=m.kind==Soil::Snow;
        const float life=wet?.43f:grass?.67f:snow?.73f:.54f;
        if(age<=0.f || age>=life) return;
        const float u=age/life, fade=1.f-Smooth(u);
        const float radius=f.size*(.8f+u*2.6f);
        if(!wet) Puff(f.a,radius,4.f+u*32.f*m.loft,m.dust,.53f*m.opacity*fade,f.seed);
        else
        {
            // A shallow crown surrounds the emerging rock.
            for(int k=0;k<12;k++){
                float a=k*.523599f,b=(k+1)*.523599f;
                Tint(m.dust,.62f*fade);
                glVertex3f(f.a.x+radius*cosf(a),f.a.y+radius*sinf(a),f.a.z);
                glVertex3f(f.a.x+radius*cosf(b),f.a.y+radius*sinf(b),f.a.z);
                Tint({.87f,.98f,1.f},.16f*fade);
                glVertex3f(f.a.x+radius*1.2f*cosf(a),f.a.y+radius*1.2f*sinf(a),f.a.z+12.f*(1-u));
            }
        }
        const int count=wet?17:grass?9:snow?16:11;
        for(int j=0;j<count;j++)
        {
            const unsigned seed=f.seed+unsigned(j)*223u;
            const float v=u*(1.f+.48f*Random01(seed+2));
            if(v>=1.f) continue;
            const float a=6.283185f*Random01(seed), dx=cosf(a),dy=sinf(a);
            const float r=f.size*(.51f+.36f*Random01(seed+1))+v*(16.f+64.f*Random01(seed+4));
            const float x=f.a.x+r*dx+v*v*17.f, y=f.a.y+r*dy;
            const float h=(14.f+55.f*Random01(seed+7))*(wet?1.38f:grass?1.1f:m.loft);
            const float z=f.a.z+4.f*v*(1.f-v)*h;
            const float w=(.9f+1.7f*Random01(seed+11))*(grass?1.34f:wet?.78f:1.f);
            const float len=grass ? 7.f : wet ? 2.f+9.f*fabsf(1.f-2.f*v) : w*1.62f;
            const float spin=grass?a+v*11.f:a;
            const float sx=w*cosf(spin),sy=w*sinf(spin);
            const float alpha=.93f*(1.f-Smooth((v-.62f)*2.63f));
            const Color color=grass ? Color{.26f+.19f*Random01(seed+14),.53f,.14f} : m.dust;
            Tint(color,alpha,snow?.93f:wet?1.18f:.53f);
            glVertex3f(x-sx,y-sy,z);
            glVertex3f(x+sx,y+sy,z);
            Tint(color,alpha,wet?1.7f:1.32f);
            glVertex3f(x-sinf(spin)*len,y+cosf(spin)*len,z+len*(grass?cosf(spin):1.f));
        }
    }

    static void GroundPass(const Impact& e,float t)
    {
        const float fade=1.f-Smooth((t-1.74f)*2.85f);
        if(t<.23f){
            const Surface& m=MaterialAt(e.center);
            const Color flash=m.kind==Soil::Water || m.kind==Soil::Snow ? Color{.73f,.91f,1.f} : Color{1.f,.61f,.23f};
            Puff(e.center,105.f+t*740.f,5.f,flash,.69f*(1.f-Smooth(t/.23f)),e.seed);
        }
        for (int i=0;i<e.lines;i++)
        {
            const Seam& b=e.cracks[i];
            const float age=t-b.start;
            if (age<=0.f) continue;
            const Surface& crack=MaterialAt(b.b);
            const float w=b.width*Smooth(age*27.f)*(crack.kind==Soil::Snow ? 1.25f : 1.f);
            Ribbon(b,1.6f,w*.85f,crack.dust,.53f*fade);
            Ribbon(b,0.f,w*.65f,{.072f,.038f,.017f},.90f*fade);
            if (crack.kind!=Soil::Snow && age<.43f) Ribbon(b,0.f,w*.23f,{1.f,.51f,.14f},.49f*Smooth(1.f-age*2.8f));
        }
        for (int i=0;i<e.rocks;i++)
        {
            const Chip& f=e.debris[i];
            const float age=t-f.start;
            if(f.size>12.f) EjectSurface(f,age);
            if (age<0.f || age>1.34f) continue;
            float w=f.size;
            // Keep contact shadows below the moving chips. Raise a small second
            // puff of local sand when the fragments land, after the initial blast.
            const bool slab=w>12.f;
            const float flight=slab ? .85f : sqrtf(f.height*.006f);
            const float u=slab ? Smooth(age*6.6f) : (std::min)(1.f,age/flight);
            const float lift=slab ? u*(1.f-Smooth((age-.49f)*2.8f)) : 4.f*u*(1.f-u);
            Point p={f.a.x+u*(f.b.x-f.a.x), f.a.y+u*(f.b.y-f.a.y), f.a.z+u*(f.b.z-f.a.z)};
            p.x-=.25f*w+lift*f.height*.16f;
            const float shade=Smooth(age*28.f)*(1.f-Smooth((age-.86f)*2.1f));
            Puff(p,w*(1.5f+.52f*lift),1.2f,{.04f,.02f,.01f},.77f*shade*(1.f-.48f*lift),f.seed);
            if (slab && age<.28f && MaterialAt(f.a).kind==Soil::Sand)
                Puff(f.a,w*1.5f,2.f,{1.f,.65f,.27f},.27f*Smooth(1.f-age*3.6f),f.seed);
            const float settle=age-flight;
            if (settle>0.f && settle<.47f)
            {
                Point tip=f.b;
                tip.x+=settle*29.f;
                const float alpha=Smooth(settle*24.f)*(1.f-Smooth(settle/.47f));
                const Surface& m=MaterialAt(f.b);
                Puff(tip,(9.f+w)*(.72f+settle*2.5f),4.f+settle*41.f*m.loft,m.dust,alpha*(slab?.54f:.29f)*m.opacity,f.seed+73);
            }
        }
    }

    static void Rock(Point p,float l,Color c,float alpha)
    {
        Tint(c,alpha,l);
        glTexCoord2f(.0048f*(p.x+.46f*p.z),.0048f*(p.y-.85f*p.z));
        Vertex(p);
    }

    static void Fragments(const Impact& e,float t)
    {

        for(int i=0;i<e.rocks;i++)
        {
            const Chip& f=e.debris[i];
            const float age=t-f.start;
            if(age<=0.f || age>=1.48f) continue;
            const Surface& source=MaterialAt(f.a);
            const Color stone=source.kind==Soil::Turf || source.kind==Soil::Snow ? Color{.59f,.52f,.44f} : source.chips;
            const bool slab=f.size>12.f;
            const float u=slab ? Smooth(age*6.6f) : (std::min)(age/sqrtf(f.height*.006f),1.f);
            const float lift=slab ? u*(1.f-Smooth((age-.49f)*2.8f)) : 4.f*u*(1.f-u);
            const float alpha=Smooth(age*29.f)*(1.f-Smooth((age-(slab?.89f:.69f))*1.81f));
            if(alpha<.01f) continue;
            const float w=f.size*(.7f+.30f*lift), height=f.height*lift;
            Point base={f.a.x+u*(f.b.x-f.a.x),f.a.y+u*(f.b.y-f.a.y),f.a.z+u*(f.b.z-f.a.z)};
            // The outer edge stays hinged to the terrain, the inner lip peels up.
            // Fractured snow is thinner and breaks into lighter, flatter pieces.
            const float crust=source.kind==Soil::Snow ? .88f : source.kind==Soil::Stone ? .74f : 1.f;
            const float tilt=slab ? height*.29f*crust : w*.23f;
            if(!slab) base.z+=height;
            base.z-=w*.65f*Smooth((age-(slab?.85f:.80f))*2.f);
            const Point peak={base.x+tilt*cosf(f.angle),base.y+tilt*sinf(f.angle),
                base.z+(slab ? height*.59f*crust : w)+w*(slab?.11f:.31f)};
            Point low[7],high[7];
            const int sides=slab ? 6 : 4;
            for(int k=0;k<sides;k++)
            {
                float a=f.angle+k*6.283185f/sides+(slab?.12f*lift:age*7.f);
                const float radius=w*(.72f+.48f*Random01(f.seed+k*9));
                const float along=cosf(a-f.angle)*radius*(slab?1.36f:1.f);
                const float across=sinf(a-f.angle)*radius*(slab?.82f:1.f);
                const float x=along*cosf(f.angle)-across*sinf(f.angle);
                const float y=along*sinf(f.angle)+across*cosf(f.angle);
                low[k]={base.x+x,base.y+y,base.z-w*.29f};
                const float slope=(std::max)(.025f,.51f-.46f*along/w+.10f*(Random01(f.seed+k*11)-.5f));
                const float rise=slab ? height*crust*slope : w*(.48f+.33f*Random01(f.seed+k*11));
                high[k]={peak.x+x*.91f,peak.y+y*.91f,base.z+rise+w*.095f};
            }
            low[sides]=low[0];high[sides]=high[0];
            for(int k=0;k<sides;k++)
            {
                const float facing=(high[k+1].y-high[k].y)*-.65f-(high[k].x-high[k+1].x)*.55f;
                const float l=.48f+.38f*(std::max)(0.f,facing/w)+.25f*Random01(f.seed+k);
                Rock(low[k],l*.55f,stone,alpha); Rock(low[k+1],l*.57f,stone,alpha); Rock(high[k],l,stone,alpha);
                Rock(high[k],l,stone,alpha); Rock(high[k+1],l,stone,alpha); Rock(low[k+1],l*.57f,stone,alpha);
                Rock(high[k],l+.35f,stone,alpha); Rock(high[k+1],l+.26f,stone,alpha); Rock(peak,l+.6f,stone,alpha);
            }
        }
    }

    static void Dust(const Impact& e,float t)
    {
        for(int i=0;i<48;i++)
        {
            const unsigned seed=e.seed+173u*i;
            const float yaw=(i+Random01(seed))*6.283185f/48.f;
            const float age=t-.14f*Random01(seed+2),life=.80f+Random01(seed+1)*.80f;
            if(age<=0.f || age>=life) continue;
            const float u=age/life;
            const float dist=39.f+(204.f+89.f*Random01(seed+9))*(1.f-expf(-age*4.4f));
            Point p;
            if(!Ground(e.center.x+cosf(yaw)*dist+u*65.f,e.center.y+sinf(yaw)*dist+u*14.f,p) ||
                fabsf(p.z-e.center.z)>57.f) continue;
            const float alpha=Smooth(age*17.f)*(1.f-Smooth(u));
            float w=(30.f+Random01(seed+6)*56.f)*(.56f+u);
            const Surface& m=MaterialAt(p);
            Puff(p,w,5.f+u*19.f*m.loft,m.dust,alpha*.41f*m.opacity,seed);
            p.z+=6.f;
            Puff(p,w*.79f,11.f+u*73.f*m.loft,m.dust,alpha*.37f*m.opacity,seed+1);
        }
    }

    static void Draw()
    {
        const DWORD now=GetTickCount();
        bool active=false;
        for (Pull& v:pulls)
        {
            if (!v.owner) continue;
            if (v.world!=World || now-v.refreshed>180u || !Hero) { v.owner=nullptr; continue; }
            const float dx=v.center.x-Hero->Object.Position[0],dy=v.center.y-Hero->Object.Position[1];
            if (dx*dx+dy*dy>1800.f*1800.f) continue;
            if (!active) { BeginPass(); active=true; }
            glBegin(GL_TRIANGLES);
            Inhale(v);
            glEnd();
        }
        for (Impact& e:pool)
        {
            if (!e.live) continue;
            const float t=(now-e.born)*.001f;
            if (e.map!=World || t>=2.1f || !Hero) { e.live=false; continue; }
            const float x=Hero->Object.Position[0]-e.center.x,y=Hero->Object.Position[1]-e.center.y;
            if (x*x+y*y>1800.f*1800.f) continue;
            if (!active) { BeginPass(); active=true; }
            glDisable(GL_TEXTURE_2D);
            glBegin(GL_TRIANGLES);
            GroundPass(e,t);
            glEnd();
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D,Bitmaps[BITMAP_MAPTILE+2].TextureNumber);
            glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
            glDepthMask(GL_TRUE);
            glBegin(GL_TRIANGLES);
            Fragments(e,t);
            glEnd();
            glDepthMask(GL_FALSE);
            glDisable(GL_TEXTURE_2D);
            glBegin(GL_TRIANGLES);
            Dust(e,t);
            glEnd();
        }
        if (active) glPopAttrib();
    }
}
