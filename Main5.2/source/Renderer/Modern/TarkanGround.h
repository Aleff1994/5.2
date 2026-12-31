#pragma once
#include "ShaderProgram.h"
#include "TarkanSurfaceMesh.h"
#include "stb_image.h"
#include <fstream>
#include <vector>
#include <algorithm>

// The client submits both its batched and individual terrain through compatibility
// attributes. Use that stream, including its per-corner world light and layer alpha.
namespace TarkanGround
{
    inline constexpr char vertex[] = R"GLSL(#version 330 compatibility
out vec2 positionXY;
out vec2 baseUV;
out vec4 terrainLight;
out float distanceZ;
void main()
{
    gl_Position = ftransform();
    positionXY = gl_Vertex.xy;
    baseUV = gl_MultiTexCoord0.xy;
    terrainLight = gl_Color;
    distanceZ = abs((gl_ModelViewMatrix * gl_Vertex).z);
}
)GLSL";

    inline constexpr char fragment[] = R"GLSL(#version 330 compatibility
in vec2 positionXY;
#ifdef RAISED_BED
in vec3 raisedPos;
in vec3 driftForm;
#endif
in vec2 baseUV;
in vec4 terrainLight;
in float distanceZ;
uniform sampler2D originalTile;
uniform sampler2DArray dryGround;
uniform float intensity;
uniform float coverage;
uniform float looseSand;
uniform int useFog;
#ifdef GROUND_RELIEF
uniform float sunStrength;
#endif
out vec4 result;

// Mirroring the UVs must also mirror the tangent-space slope.
vec2 stoneUV(vec2 xy) {
    // An irregular wind-eroded boundary softens mirror symmetry at tile turns.
    vec2 uv=mat2(.9004,-.435,.435,.9004)*xy/478.+vec2(.44,.29);
    uv+=vec2(.088*sin(uv.y*3.74+sin(uv.x*1.92))+.041*cos(uv.x*4.6+uv.y*3.8),
             .093*sin(uv.x*4.35+.8*cos(uv.y*2.15))+.048*sin(uv.y*5.15-uv.x*3.76));
    return uv;
}
vec2 orientation(vec2 uv) { return 1.0-2.0*mod(floor(uv),2.0); }
void main()
{
    #ifdef RAISED_BED
    vec4 original=vec4(.62,.54,.45,1.);
    #else
    vec4 original=texture(originalTile,baseUV);
    #endif
    vec2 p=mat2(.9004,-.435,.435,.9004)*positionXY/478.0+vec2(.44,.29);
    vec2 uv=stoneUV(positionXY);
    vec3 plate=texture(dryGround,vec3(uv,0.)).rgb;
    vec3 surface=plate;
    float rock=1.;
#ifdef VARIATION
    vec2 q=mat2(.894,.448,-.448,.894)*p*.78+vec2(.18,.35);
    vec3 powder=texture(dryGround,vec3(q,1.)).rgb;
    // Low dunes collect on the lee side and feather across cracks in the bedrock.
    vec2 d=positionXY*.0051;
    float wind=sin(d.x*.88+d.y*.32+.5*sin(d.y))+.67*cos(d.y*1.23-d.x*.23)+.31*sin(d.x*1.54+d.y*1.14);
    float level=dot(plate,vec3(.30,.59,.11));
    rock=smoothstep(-.64,.36,wind+(level-.58)*.45+.27-looseSand);
    surface=mix(powder*vec3(.97,.91,.80),plate,rock);
#endif
    vec3 luminance=vec3(.30,.59,.11);
    // The rock tiles keep the original dark edges below the windblown dust.
    float mask=coverage<.5 ? coverage*smoothstep(.12,.5,dot(original.rgb,luminance)) : coverage;
    vec3 warm=(surface-vec3(.62,.54,.45))*1.02+vec3(.68,.575,.465);
#ifdef GROUND_RELIEF
    vec3 rockData=texture(dryGround,vec3(uv,2.)).rgb;
    vec2 slope=mat2(.9004,.435,-.435,.9004)*(rockData.rg*2.-1.)*orientation(uv);
    float cavity=rockData.b;
#ifdef VARIATION
    vec3 sandData=texture(dryGround,vec3(q,3.)).rgb;
    vec2 fine=mat2(.894,-.448,.448,.894)*(sandData.rg*2.-1.)*orientation(q);
    slope=mix(fine,slope,rock);
    cavity=mix(sandData.b,cavity,rock);
#endif
    vec3 normal=normalize(vec3(slope*1.22,1.));
    vec3 sun=normalize(vec3(-.84,.57,.57));
    float diffuse=dot(normal,sun)-sun.z;
    warm*=mix(.51,1.,cavity)*(1.+sunStrength*clamp(diffuse,-.72,.46));
#endif
#ifdef RAISED_BED
    // Sloped triangles receive a second, broader response to a low sun.

#ifdef GROUND_RELIEF
    vec3 face=normalize(cross(dFdx(raisedPos),dFdy(raisedPos)));
    if(face.z<0.)face=-face;
    vec3 smoothSand=normalize(vec3(driftForm.xy,1.));
    face=normalize(mix(face,smoothSand,.78*driftForm.z));
    float form=dot(face,normalize(vec3(-.84,.57,.57)))-.49;
    warm*=1.+sunStrength*clamp(form,-.82,.5);
#endif
#endif
    #ifdef RAISED_BED
    vec3 albedo=clamp(warm,0.,1.);
    #else
    vec3 albedo=mix(original.rgb,clamp(warm,0.,1.),intensity*mask);
    #endif
    vec3 rgb=albedo*terrainLight.rgb;
    if(useFog!=0) rgb=mix(gl_Fog.color.rgb,rgb,clamp((gl_Fog.end-distanceZ)*gl_Fog.scale,0.,1.));
    result=vec4(rgb,original.a*terrainLight.a);
}

)GLSL";

    class Ground
    {
        ShaderProgram shader;
        SurfaceMesh mesh;
        RaisedBed bed;
        bool elevated=false;
        bool geometry=false;
        GLuint albedo = 0;
        GLint lastTexture = 0;
        bool configured = false, enabled = false, attempted = false, active = false;
        int strength = 85;
        bool variation = true;
        bool relief = true;
        int sun = 50;
        unsigned tileMask = 0, loggedTiles = 0;

        static void Report(const char* message)
        {
            FILE* log = nullptr;
            if (fopen_s(&log, "TarkanGround.log", "ab") == 0 && log)
            {
                fprintf(log, "%s\n", message);
                fclose(log);
            }
        }

        static unsigned char* ReadTile(const char* path)
        {
            std::ifstream file(path,std::ios::binary|std::ios::ate);
            const auto bytes=file.tellg();
            if(bytes<8 || bytes>8*1024*1024)return nullptr;
            std::vector<unsigned char> data(static_cast<size_t>(bytes));
            file.seekg(0);
            if(!file.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size())))return nullptr;
            int w=0,h=0,n=0;
            if(!stbi_info_from_memory(data.data(),int(data.size()),&w,&h,&n) || w!=1024 || h!=1024)
                return nullptr;
            return stbi_load_from_memory(data.data(),int(data.size()),&w,&h,&n,3);
        }

        // Once per material load. A small blur suppresses grain in the normal map,
        // a wider stencil gives contact darkening in low cracks. No map height writes.
        static void BakeNormals(const unsigned char* pixels,int layer)
        {
            constexpr int size=1024;
            std::vector<float> field(size*size), smoothed(size*size);
            std::vector<unsigned char> normals(size*size*3);
            for(int i=0;i<size*size;++i)
                field[i]=(pixels[3*i]*.30f+pixels[3*i+1]*.59f+pixels[3*i+2]*.11f)/255.f;
            auto edge=[](int t){return (std::clamp)(t,0,1023);};
            for(int y=0;y<size;++y) for(int x=0;x<size;++x)
            {
                int i=y*size+x;
                smoothed[i]=(.5f*field[i]+.125f*(field[y*size+edge(x-1)]+field[y*size+edge(x+1)]
                                             +field[edge(y-1)*size+x]+field[edge(y+1)*size+x]));
            }
            auto encode=[](float t){return (unsigned char)(255.f*(std::clamp)(t,0.f,1.f)+.5f);};
            for(int y=0;y<size;++y) for(int x=0;x<size;++x)
            {
                auto at=[&](int u,int v){return smoothed[edge(y+v)*size+edge(x+u)];};
                int i=y*size+x;
                float k=layer==0 ? 1.05f : .97f;
                float dx=at(-2,0)-at(2,0)+.57f*(at(-6,0)-at(6,0));
                float dy=at(0,-2)-at(0,2)+.57f*(at(0,-6)-at(0,6));
                const float ring=.25f*(at(9,0)+at(-9,0)+at(0,9)+at(0,-9));
                normals[3*i]=encode(.5f+dx*k);
                normals[3*i+1]=encode(.5f+dy*k);
                normals[3*i+2]=encode(1.f-3.f*fmaxf(0.f,ring-at(0,0)-.018f));
            }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,layer+2,size,size,1,GL_RGB,GL_UNSIGNED_BYTE,normals.data());
        }

        bool Load()
        {
            glGenTextures(1,&albedo);
            if(!albedo)return false;
            constexpr GLenum target=GL_TEXTURE_2D_ARRAY;
            glBindTexture(target,albedo);
            glTexParameteri(target,GL_TEXTURE_WRAP_S,GL_MIRRORED_REPEAT);
            glTexParameteri(target,GL_TEXTURE_WRAP_T,GL_MIRRORED_REPEAT);
            glTexParameteri(target,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(target,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexImage3D(target,0,GL_RGB8,1024,1024,(relief?4:variation?2:1),0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
            const char* paths[]={"Data\\World9\\TarkanSlab.png","Data\\World9\\TarkanDune.png"};
            for(int i=0;i<(variation?2:1);++i)
            {
                auto* pixels=ReadTile(paths[i]);
                if(!pixels)return false;
                glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
                glPixelStorei(GL_UNPACK_ALIGNMENT,1);
                glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
                glPixelStorei(GL_UNPACK_IMAGE_HEIGHT,0);
                glPixelStorei(GL_UNPACK_SKIP_IMAGES,0);
                glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
                glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
                glTexSubImage3D(target,0,0,0,i,1024,1024,1,GL_RGB,GL_UNSIGNED_BYTE,pixels);
                if(relief)BakeNormals(pixels,i);
                stbi_image_free(pixels);
                glPopClientAttrib();
            }
            glGenerateMipmap(target);
            GLint mipWidth=0;
            glGetTexLevelParameteriv(target,10,GL_TEXTURE_WIDTH,&mipWidth);
            if(mipWidth!=1)return false;


            std::string error, source(fragment);
            if (variation) source.insert(source.find('\n')+1, "#define VARIATION\n");
            if (relief) source.insert(source.find('\n')+1, "#define GROUND_RELIEF\n");
            if (!shader.Build(vertex, source.c_str(), error))
            {
                Report(error.c_str());
                return false;
            }
            shader.Bind();
            shader.SetInt("originalTile",0);
            shader.SetInt("dryGround",1);
            shader.SetFloat("intensity",strength*.01f);
            if (relief) shader.SetFloat("sunStrength",sun*.01f);
            glUseProgram(0);
            elevated=bed.Init(source,sun,error);
            if(!elevated)Report(error.c_str());
            elevated=elevated && bed.Ready();
            geometry=mesh.Init(sun,error,bed);
            if(!geometry) Report(error.c_str());
            Report(elevated ? "Tarkan: displaced bed ready" : "Tarkan: flat fallback");
            return true;
        }

    public:
        void Reset()
        {
            bed.Reset();
            mesh.Reset();
            elevated=false;
            shader.Reset();
            if (albedo) glDeleteTextures(1, &albedo);
            albedo = 0;
            attempted = configured = active = false;
        }

        void Begin(bool refresh)
        {
            if (!configured || refresh)
            {
                Reset();
                configured = true;
                enabled = GetPrivateProfileIntA("TarkanGround","Enabled",0,".\\config.ini") != 0;
                strength = (std::clamp)(int(GetPrivateProfileIntA("TarkanGround","Strength",85,".\\config.ini")),0,100);
                variation = GetPrivateProfileIntA("TarkanGround","Variation",1,".\\config.ini") != 0;
                relief = GetPrivateProfileIntA("TarkanGround","Relief",1,".\\config.ini") != 0;
                sun = (std::clamp)(int(GetPrivateProfileIntA("TarkanGround","SideLight",55,".\\config.ini")),0,100);
                tileMask = loggedTiles = 0;
            }
            if (!enabled || !strength || (attempted && !albedo)) return;
            GLint program = 0, unit = 0;
            glGetIntegerv(GL_CURRENT_PROGRAM,&program);
            glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
            if (program || unit!=GL_TEXTURE0) return;
            glActiveTexture(GL_TEXTURE1);
            glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&lastTexture);
            if (!attempted)
            {
                attempted = true;
                if (!Load())
                {
                    Report("Tarkan ground unavailable. Using original ground.");
                    glBindTexture(GL_TEXTURE_2D_ARRAY,lastTexture);
                    glActiveTexture(GL_TEXTURE0);
                    Reset();
                    configured = attempted = true;
                    return;
                }
            }
            else glBindTexture(GL_TEXTURE_2D_ARRAY,albedo);
            glActiveTexture(GL_TEXTURE0);
            shader.Bind();
            shader.SetInt("useFog",glIsEnabled(GL_FOG) ? 1 : 0);
            glUseProgram(0);
            active = true;
        }

        bool Collecting() const { return active && (geometry || elevated); }

        void AddTile(int x,int y,const float corners[][3],const float colors[][3])
        {
            if(active && geometry) mesh.Add(x,y,corners,colors);
            if(active && elevated) bed.Add(corners,colors);
        }

        bool Bind(int tile)
        {
            if (!active || tile < 0 || (tile > 4 && (tile < 7 || tile > 10))) return false;
            GLint program = 0;
            glGetIntegerv(GL_CURRENT_PROGRAM,&program);
            if (program) return false;
            shader.Bind();
            shader.SetFloat("coverage",tile>=7 ? .43f : tile==0 ? 1.f : tile==1 ? .96f : .91f);
            if(variation)shader.SetFloat("looseSand",tile==0 ? .42f : tile==1 ? .15f : tile>=7 ? -.58f : -.18f);
            tileMask |= 1u << tile;
            return true;
        }

        void End()
        {
            if (!active) return;
            if (elevated) bed.Draw();
            if (geometry) mesh.Draw();
            if (tileMask != loggedTiles)
            {
                char message[128] = {};
                sprintf_s(message, "Tarkan 3D pass: mask=0x%03X strength=%d variation=%d relief=%d sun=%d",
                          tileMask,strength,int(variation),int(relief),sun);
                Report(message);
                loggedTiles = tileMask;
            }
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D_ARRAY,lastTexture);
            glActiveTexture(GL_TEXTURE0);
            active = false;
        }
    };

    inline Ground& Material()
    {
        static Ground ground;
        return ground;
    }
}
