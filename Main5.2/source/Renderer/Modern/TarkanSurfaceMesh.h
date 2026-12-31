#pragma once
#include "ShaderProgram.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <cstddef>

namespace TarkanGround
{
    // A tile stores only the four positions and lights already accepted by the
    // terrain pass. Its triangles stay local to this draw, never to the map.
    inline constexpr char heightCode[]=R"GLSL(
uniform sampler2DArray dryGround;
uniform float sandHeight;
uniform float stoneHeight;
// All geometry is fixed in world space. Visibility is decided by the terrain pass.
float weightAt(vec2 xy){
    vec2 d=xy*.0051;
    return smoothstep(-.64,.36,sin(d.x*.88+d.y*.32+.5*sin(d.y))+
         .67*cos(d.y*1.23-d.x*.23)+.31*sin(d.x*1.54+d.y*1.14)-.05);
}
vec2 stoneUV(vec2 xy) {
    // An irregular wind-eroded boundary softens mirror symmetry at tile turns.
    vec2 uv=mat2(.9004,-.435,.435,.9004)*xy/478.+vec2(.44,.29);
    uv+=vec2(.088*sin(uv.y*3.74+sin(uv.x*1.92))+.041*cos(uv.x*4.6+uv.y*3.8),
             .093*sin(uv.x*4.35+.8*cos(uv.y*2.15))+.048*sin(uv.y*5.15-uv.x*3.76));
    return uv;
}
float windBed(vec2 xy){
    vec2 d=mat2(.86,.51,-.51,.86)*xy;
    float bend=sin(.023*d.y+.68*sin(.015*d.x));
    float bank=.034*d.x+1.12*bend+.48*sin(.013*d.x-.037*d.y);
    float bankHeight=.5+.5*sin(bank+.26*sin(bank));
    float pocket=.5+.5*sin(.022*d.y+.63*sin(.024*d.x)+.46*cos(bank));
    float crest=.139*d.x+2.35*bend+1.26*sin(.037*d.x-.053*d.y);
    float ripple=.5+.5*sin(crest+.33*sin(crest));
    return .45+(4.6+4.3*pocket)*bankHeight+(.95+3.7*pocket)*ripple*ripple;
}
float lift(vec2 xy,out vec3 driftNormal){
    float rock=weightAt(xy);
    float bed=textureLod(dryGround,vec3(stoneUV(xy),0.),3.45).r;
    float stone=stoneHeight*(1.2+13.2*smoothstep(.225,.738,bed));
    float sand=(1.-rock)*sandHeight;
    float h=0.;
    driftNormal=vec3(0.);
    if(sand>0.){
        h=windBed(xy);
        vec2 slope=vec2(windBed(xy-vec2(2.,0.))-windBed(xy+vec2(2.,0.)),
                        windBed(xy-vec2(0.,2.))-windBed(xy+vec2(0.,2.)))*.25;
        driftNormal=vec3(slope*sandHeight,1.-rock);
    }
    return rock*stone+sand*h;
}
float lift(vec2 xy){
    vec3 unused;
    return lift(xy,unused);
}
)GLSL";

    // Regular grid shared by every visible cell. No modification to the map's
    // walkable height, movement packets, paths or character footholds.
    class RaisedBed
    {
        struct Cell {float x,y,width,unused;float z[4];float rgb[4][3];};
        std::vector<Cell> cells;
        GLuint vao=0, indices=0, instances=0;
        int steps=0;
        float sandScale=0.f, stoneScale=0.f;
        ShaderProgram program;
        static constexpr char vs[]=R"GLSL(#version 330 compatibility
layout(location=0) in vec4 origin;
layout(location=1) in vec4 z;
layout(location=2) in vec3 c0;
layout(location=3) in vec3 c1;
layout(location=4) in vec3 c2;
layout(location=5) in vec3 c3;
uniform int steps;
out vec2 positionXY;
out vec3 raisedPos;
out vec3 driftForm;
out vec2 baseUV;
out vec4 terrainLight;
out float distanceZ;
)GLSL";
        static constexpr char place[]=R"GLSL(
void main(){
    float x=float(gl_VertexID%(steps+1))/float(steps);
    float y=float(gl_VertexID/(steps+1))/float(steps);
    vec4 w=vec4(1.-max(x,y),max(0.,x-y),min(x,y),max(0.,y-x));
    positionXY=origin.xy+vec2(x,y)*origin.z;
    vec4 point=vec4(positionXY,dot(w,z)+lift(positionXY,driftForm),1.);
    raisedPos=point.xyz;
    gl_Position=gl_ModelViewProjectionMatrix*point;
    baseUV=vec2(x,y);
    terrainLight=vec4(c0*w.x+c1*w.y+c2*w.z+c3*w.w,1.);
    distanceZ=abs((gl_ModelViewMatrix*point).z);
}
)GLSL";
    public:
        void Reset()
        {
            if(vao)glDeleteVertexArrays(1,&vao);
            if(indices)glDeleteBuffers(1,&indices);
            if(instances)glDeleteBuffers(1,&instances);
            vao=indices=instances=0;
            cells.clear();
            program.Reset();
        }
        bool Ready() const { return vao!=0; }
        void SetHeights(ShaderProgram& target) const
        {
            target.SetFloat("sandHeight",sandScale);
            target.SetFloat("stoneHeight",stoneScale);
        }
        bool Init(std::string material,int sun,std::string& error)
        {
            const char* file=".\\config.ini";
            if(!GetPrivateProfileIntA("TarkanGround","Distance",8,file))return true;
            stoneScale=GetPrivateProfileIntA("TarkanGround","RockRelief",1,file)?1.f:0.f;
            bool dunes=GetPrivateProfileIntA("TarkanGround","Dunes",1,file) && material.find("#define VARIATION")!=std::string::npos;
            sandScale=dunes ? .01f*(std::clamp)(int(GetPrivateProfileIntA("TarkanGround","SandHeight",100,file)),0,110):0.f;
            if(!stoneScale && !sandScale)return true;
            steps=(std::clamp)(int(GetPrivateProfileIntA("TarkanGround","Grid",14,file)),8,24);
            material.insert(material.find('\n')+1,"#define RAISED_BED\n");
            std::string displaced=std::string(vs)+heightCode+place;
            if(!program.Build(displaced.c_str(),material.c_str(),error))return false;
            program.Bind();
            program.SetInt("steps",steps);
            program.SetInt("dryGround",1);
            SetHeights(program);
            if(material.find("#define GROUND_RELIEF")!=std::string::npos) program.SetFloat("sunStrength",sun*.01f);
            if(material.find("#define VARIATION")!=std::string::npos) program.SetFloat("looseSand",.42f);
            glUseProgram(0);
            glGenVertexArrays(1,&vao);glGenBuffers(1,&instances);glGenBuffers(1,&indices);
            if(!vao||!indices||!instances){Reset();return false;}
            GLint oldVAO,oldVBO;
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVAO);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldVBO);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,instances);
            for(int i=0;i<6;++i){
                size_t offset=i<2?16*i:32+12*(i-2);
                glEnableVertexAttribArray(i);
                glVertexAttribPointer(i,i<2?4:3,GL_FLOAT,GL_FALSE,sizeof(Cell),(void*)offset);
                glVertexAttribDivisor(i,1);
            }
            std::vector<GLushort> grid;
            for(int y=0;y<steps;y++)for(int x=0;x<steps;x++){
                GLushort a=GLushort(y*(steps+1)+x), b=a+1, d=a+steps+1, e=d+1;
                grid.insert(grid.end(),{a,b,e,a,e,d});
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indices);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,grid.size()*sizeof(GLushort),grid.data(),GL_STATIC_DRAW);
            glBindVertexArray(oldVAO);glBindBuffer(GL_ARRAY_BUFFER,oldVBO);
            cells.reserve(640);
            return true;
        }

        void Add(const float xyz[][3],const float light[][3])
        {
            if(!vao)return;
            float width=xyz[1][0]-xyz[0][0];
            if(width<99.f || width>101.f)return;
            Cell cell={xyz[0][0],xyz[0][1],width,1.f};
            for(int v=0;v<4;v++){
                cell.z[v]=xyz[v][2];
                if(fabsf(cell.z[v]-cell.z[0])>40.f)return;
                for(int j=0;j<3;j++)cell.rgb[v][j]=light[v][j];
            }
            cells.push_back(cell);
        }
        void Draw()
        {
            if(cells.empty())return;
            GLint va,buf,prev;
            glGetIntegerv(GL_CURRENT_PROGRAM,&prev);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&va);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buf);
            glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
            glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);
            program.Bind();
            program.SetInt("useFog",glIsEnabled(GL_FOG)?1:0);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,instances);
            glBufferData(GL_ARRAY_BUFFER,cells.size()*sizeof(Cell),cells.data(),GL_STREAM_DRAW);
            glDrawElementsInstanced(GL_TRIANGLES,6*steps*steps,GL_UNSIGNED_SHORT,nullptr,GLsizei(cells.size()));
            cells.clear();
            glBindVertexArray(va);glBindBuffer(GL_ARRAY_BUFFER,buf);glUseProgram(prev);
            glPopAttrib();
        }
    };

    class SurfaceMesh
    {
        struct Vertex { float x,y,z,r,g,b,a,material; };
        struct Patch
        {
            float x,y,scale,z0,z1,z2,z3;
            float light[3];
            float height(float u,float v) const
            {
                // The same 0-2 diagonal used by the terrain triangle fan.
                return z0 + u*(z1-z0) + v*(z3-z0) + fminf(u,v)*(z2+z0-z1-z3);
            }
        };

        struct Random
        {
            unsigned seed;
            float next()
            {
                seed ^= seed<<13;
                seed ^= seed>>17;
                seed ^= seed<<5;
                return (seed & 65535u)*(1.f/65536.f);
            }
        };

        GLuint vao=0, stream=0;
        ShaderProgram program;
        std::vector<Vertex> solid, shade;
        bool raised=false;
        bool stones=true, grass=true, shadows=true;

        float sunlight=.55f;

        inline static constexpr char vs[]=R"GLSL(#version 330 compatibility
layout(location=0) in vec3 pos;
layout(location=1) in vec4 tint;
layout(location=2) in float kind;
out vec4 colored;
out vec3 world;
out float rangeZ;
flat out float surface;
void main(){
    vec3 samplePos=pos;
#ifdef ROCK_LIFT
    samplePos.z+=lift(pos.xy);
#endif
    gl_Position=gl_ModelViewProjectionMatrix*vec4(samplePos,1.);
    rangeZ=abs((gl_ModelViewMatrix*vec4(samplePos,1.)).z);
    colored=tint; world=samplePos; surface=kind;
}
)GLSL";
        inline static constexpr char fs[]=R"GLSL(#version 330 compatibility
uniform sampler2DArray strata;
uniform int fogged;
in vec4 colored;
in vec3 world;
in float rangeZ;
flat in float surface;
out vec4 result;
void main(){
    vec3 c=colored.rgb;
    if(surface>0.5 && surface<1.5){
        vec2 coord=(world.xy+vec2(.42,-.62)*world.z)/180.;
        c*=texture(strata,vec3(coord,0.)).rgb*vec3(1.12,1.07,.96);
    }
    if(fogged!=0)c=mix(gl_Fog.color.rgb,c,clamp((gl_Fog.end-rangeZ)*gl_Fog.scale,0.,1.));
    result=vec4(c,colored.a);
}
)GLSL";

        // Depth-tested stone fragments share the same displaced ground as the tufts.
        void mound(const Patch& p, Random& rng, float u,float v,float size,float h,float yaw)
        {
            const int count=6;
            const float length=size*1.42f, width=size*.89f;
            const float cs=cosf(yaw),sn=sinf(yaw), mat=1.f;
            auto vertex=[&](float x,float y,float elevation,float l,float alpha,float material){
                float a=u+x*cs-y*sn, b=v+x*sn+y*cs;
                float warm=.92f;
                return Vertex{p.x+a*p.scale,p.y+b*p.scale,p.height(a,b)+elevation*p.scale,
                    p.light[0]*l*warm,p.light[1]*l,p.light[2]*l*(1.05f),alpha,material};
            };
            const float chipped=.93f+.28f*rng.next();
            Vertex edge[11], rim[11], shadow[11];
            const Vertex top=vertex(-.21f*length,.03f*width,h,1.1f,1.f,mat);
            const Vertex under=vertex(.21f*size,-.14f*size,.011f,.085f,.80f,0);
            for(int i=0;i<count;++i){
                float a=(i+.44f*rng.next())*6.2831853f/count;
                float r=.70f+.45f*rng.next(), x=length*r*cosf(a), y=width*r*sinf(a);
                float topZ=h*(.70f+.28f*rng.next()-.21f*x/length);
                float sun=(-.81f*(cs*x-sn*y)+.58f*(sn*x+cs*y))/size;
                float l=(chipped)+sunlight*sun*(.50f);
                edge[i]=vertex(x,y,-.012f,.28f,1.f,mat);
                rim[i]=vertex(x*(.81f),y*(.84f),topZ,l,1.f,mat);
                shadow[i]=vertex(x*1.55f+.90f*h,y*1.55f-.69f*h,.012f,0.f,0,0);
            }
            edge[count]=edge[0];rim[count]=rim[0];shadow[count]=shadow[0];
            for(int i=0;i<count;++i){
                if(shadows) shade.insert(shade.end(),{under,shadow[i],shadow[i+1]});
                auto face=[&](Vertex a,Vertex b,Vertex d,float gain){
                    {
                        const float l=(a.r+b.r+d.r)*gain/3.f;
                        const float ratio=1.f/fmaxf(.001f,p.light[0]);
                        for(Vertex* pt:{&a,&b,&d}){
                            pt->r=l;pt->g=l*p.light[1]*ratio;pt->b=l*p.light[2]*ratio;
                        }
                    }

                    solid.insert(solid.end(),{a,b,d});
                };
                face(edge[i],edge[i+1],rim[i],.92f);
                face(rim[i],edge[i+1],rim[i+1],1.f);
                face(rim[i],rim[i+1],top,.95f+.21f*rng.next());
            }
        }

        void tuft(const Patch& p,Random& rng,float u,float v,float size)
        {
            const float z=p.height(u,v),x=p.x+u*p.scale,y=p.y+v*p.scale;
            for(int i=0;i<11;++i){
                float angle=i*2.39996f+u+v, lean=(.25f+.76f*rng.next())*size;
                float dx=cosf(angle),dy=sinf(angle);
                float width=.082f*size, h=size*(.61f+.58f*rng.next());
                float a=x+.16f*size*dx,b=y+.16f*size*dy;
                float k=.81f+.43f*rng.next();
                auto blade=[&](float px,float py,float pz,float light){
                    return Vertex{px,py,pz,light*k*p.light[0],light*k*p.light[1]*.76f,
                        light*k*p.light[2]*.31f,1.f,3.f};
                };
                Vertex tip=blade(a+(dx+.43f)*lean,b+dy*lean,z+h,1.05f);
                solid.insert(solid.end(),{blade(a-width*dy,b+width*dx,z-1,.21f),
                    blade(a+width*dy,b-width*dx,z-1,.38f),tip});
                if(shadows) shade.insert(shade.end(),{
                    {a-width,b,z+1,.06f,.03f,0,.38f,0},{a+width,b+width,z+1,.06f,.03f,0,.38f,0},
                    {tip.x+.72f*h,tip.y-.52f*h,z+1,0,0,0,0,0}});
            }
        }

    public:
        void Reset()
        {
            if(stream)glDeleteBuffers(1,&stream);
            if(vao)glDeleteVertexArrays(1,&vao);
            vao=stream=0;
            program.Reset();
            solid.clear();shade.clear();
        }

        bool Init(int sun,std::string& error,const RaisedBed& bed)
        {
            auto option=[](const char* key,int value){
                return int(GetPrivateProfileIntA("TarkanGround",key,value,".\\config.ini"));
            };

            grass=option("DryGrass",1)!=0;
            stones=option("Stones",1)!=0;
            shadows=option("ContactShadows",1)!=0;
            sunlight=.01f*sun;
            raised=bed.Ready();
            if(!option("Distance",8) || (!grass && !stones)) return true;
            std::string source(vs);
            if(raised)source.insert(source.find('\n')+1,std::string("#define ROCK_LIFT\n")+heightCode);
            if(!program.Build(source.c_str(),fs,error))return false;
            if(raised){
                program.Bind();
                bed.SetHeights(program);
                glUseProgram(0);
            }
            glGenBuffers(1,&stream);
            glGenVertexArrays(1,&vao);
            if(!vao||!stream)return false;
            GLint lastVAO=0,lastVBO=0;
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&lastVAO);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&lastVBO);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,stream);
            for(int j=0;j<3;++j)glEnableVertexAttribArray(j);
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
            glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,r));
            glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,material));
            glBindVertexArray(lastVAO);
            glBindBuffer(GL_ARRAY_BUFFER,lastVBO);
            solid.reserve(40000);shade.reserve(18000);
            return true;
        }

        void Add(int tx,int ty,const float corners[][3],const float colors[][3])
        {
            if(!vao) return;
            const float size=corners[1][0]-corners[0][0];
            if(size<=0.f || size>101.f)return;
            Patch p={corners[0][0],corners[0][1],size,corners[0][2],corners[1][2],corners[2][2],corners[3][2]};
            if(fabsf(p.z0-p.z2)>34.f || fabsf(p.z1-p.z3)>34.f)return;
            unsigned key=unsigned(tx)*73856093u ^ unsigned(ty)*19349663u ^ 0xa2739d41u;
            Random random{key|1u};
            random.next();
            float u=.30f+.40f*random.next(),v=.30f+.40f*random.next();
            float zone=.5f+.25f*sinf(tx*.71f+ty*.37f)+.25f*cosf(ty*.88f-tx*.32f);
            float type=random.next();
            for(int i=0;i<3;++i)
                p.light[i]=((1-u)*colors[0][i]+u*colors[1][i])*(1-v)+((1-u)*colors[3][i]+u*colors[2][i])*v;
            if(stones && type<.064f+.28f*zone){
                float yaw=random.next()*6.2831853f;
                const float group=random.next();
                float w=(.081f+.228f*group*group);
                mound(p,random,u,v,w,w*(.32f+.44f*random.next()),yaw);
                for(int k=0;k<5;++k){
                    float s=(.014f+.063f*random.next());
                    float a=yaw+k*2.1f;
                    const float offset=.067f+w*.78f+.155f*random.next();
                    mound(p,random,u+offset*cosf(a),v+offset*sinf(a),s,s*.62f,a);
                }
            }
            if(grass && (key%17u)<4u && zone>.37f)
                tuft(p,random,u+.09f,v-.11f,(.154f+.128f*random.next())*size);
        }

        void Draw()
        {
            if(solid.empty())return;
            GLint oldVAO=0,oldVBO=0,oldProgram=0;
            glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVAO);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldVBO);
            glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
            program.Bind();
            program.SetInt("strata",1);
            if(raised){
                program.SetInt("dryGround",1);
            }
            program.SetInt("fogged",glIsEnabled(GL_FOG)?1:0);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,stream);
            auto submit=[&](std::vector<Vertex>& batch){
                glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(batch.size()*sizeof(Vertex)),batch.data(),GL_STREAM_DRAW);
                glDrawArrays(GL_TRIANGLES,0,GLsizei(batch.size()));
                batch.clear();
            };
            if(!shade.empty()){
                glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_FALSE);

                submit(shade);
            }
            glDisable(GL_BLEND);glDepthMask(GL_TRUE);
            if(!solid.empty()) submit(solid);
            glBindVertexArray(oldVAO);
            glBindBuffer(GL_ARRAY_BUFFER,oldVBO);
            glUseProgram(oldProgram);
            glPopAttrib();
        }
    };
}
