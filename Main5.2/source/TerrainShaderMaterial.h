#pragma once

// Desktop compatibility adapter for the supplied terrain PBR shader.
// Scoped to Lorencia's opaque/blended ground; water and UI retain their materials.
namespace TerrainShaderMaterial
{
    struct State {
        GLuint id;
        GLint albedo, texel, eye, sun, strength, wetness, fog, fogMode;
        bool attempted, enabled;
        float amount;
        DWORD configAt, logAt;
        unsigned draws;
        State() : id(0), attempted(false), enabled(false), amount(.7f),
                  configAt(0), logAt(0), draws(0) {}
    };
    inline State& Get() { static State s; return s; }
    inline void Log(const char* message) {
        static const bool enabled = GetPrivateProfileIntA("Renderer", "Stats", 0, ".\\config.ini") != 0;
        if (!enabled) return;
        FILE* f = fopen("TerrainShaderMaterial.log", "a");
        if(f) { fprintf(f,"Time=%lu %s\n",GetTickCount(),message); fclose(f); }
    }
    inline bool Read(const char* path,std::string& text) {
        FILE* f=fopen(path,"rb");
        if(!f) return false;
        fseek(f,0,SEEK_END); long size=ftell(f); rewind(f);
        if(size<=0 || size>131072) { fclose(f); return false; }
        text.resize(size);
        const bool ok=fread(&text[0],1,size,f)==static_cast<size_t>(size);
        fclose(f); return ok;
    }
    inline GLuint Compile(GLenum kind,const char* text) {
        GLuint shader=glCreateShader(kind);
        if(!shader) return 0;
        glShaderSource(shader,1,&text,NULL); glCompileShader(shader);
        GLint ok=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(ok) return shader;
        char error[2048]={}; glGetShaderInfoLog(shader,sizeof(error),NULL,error);
        Log(error); glDeleteShader(shader); return 0;
    }
    inline GLuint Program() {
        State& s=Get();
        if(s.attempted) return s.id;
        s.attempted=true;
        if(!GLEW_VERSION_2_0) { Log("Fallback=OpenGL2Unavailable"); return 0; }
        std::string vertex,fragment;
        if(!Read("Data\\Shader\\TerrainMaterial.vs",vertex) ||
           !Read("Data\\Shader\\TerrainMaterial.fs",fragment)) {
            Log("Fallback=MissingShaderFiles"); return 0;
        }
        GLuint vs=Compile(GL_VERTEX_SHADER,vertex.c_str());
        GLuint fs=Compile(GL_FRAGMENT_SHADER,fragment.c_str());
        if(vs && fs) {
            s.id=glCreateProgram();
            if(s.id) {
                glAttachShader(s.id,vs); glAttachShader(s.id,fs); glLinkProgram(s.id);
                GLint ok=0; glGetProgramiv(s.id,GL_LINK_STATUS,&ok);
                if(!ok) {
                    char error[2048]={}; glGetProgramInfoLog(s.id,sizeof(error),NULL,error);
                    Log(error); glDeleteProgram(s.id); s.id=0;
                }
            }
        }
        if(vs) glDeleteShader(vs);
        if(fs) glDeleteShader(fs);
        if(!s.id) { Log("Fallback=CompileOrLinkFailure"); return 0; }
        s.albedo=glGetUniformLocation(s.id,"uAlbedo");
        s.texel=glGetUniformLocation(s.id,"uTexel");
        s.eye=glGetUniformLocation(s.id,"uEye");
        s.sun=glGetUniformLocation(s.id,"uSun");
        s.strength=glGetUniformLocation(s.id,"uStrength");
        s.wetness=glGetUniformLocation(s.id,"uWetness");
        s.fog=glGetUniformLocation(s.id,"uFog");
        s.fogMode=glGetUniformLocation(s.id,"uFogMode");
        Log("Ready=1 Material=GGX AlbedoDerivedDetail=1 AuthoredNormalMRAO=0 Map=Lorencia");
        return s.id;
    }
    inline void Update(bool settingsReloaded) {
        State& s=Get(); DWORD now=GetTickCount();
        if (settingsReloaded) {
            s.enabled=GetPrivateProfileIntA("TerrainShader","Lorencia",0,".\\config.ini")!=0;
            int amount=GetPrivateProfileIntA("TerrainShader","Strength",70,".\\config.ini");
            s.amount=(amount<0?0:amount>100?100:amount)*.01f;
            // Warm-up before issuing any terrain glBegin / batch draw.
            if(s.enabled) Program();
        }
        if(s.enabled && now-s.logAt>=5000) {
            char text[160]={};
            sprintf_s(text,"Ready=%d Draws=%u Strength=%.2f",s.id?1:0,s.draws,s.amount);
            Log(text); s.draws=0; s.logAt=now;
        }
    }
    class Scope {
        GLint previous;
        bool active;
    public:
        Scope(bool allowed,int texture,const float* eye,const float* sun,float rain)
            : previous(0),active(false) {
            State& s=Get();
            if(!allowed || !s.enabled || !s.id || texture<0 || texture>13 || texture==5) return;
            glGetIntegerv(GL_CURRENT_PROGRAM,&previous);
            if(previous!=0) return;
            GLint unit=GL_TEXTURE0,mode=GL_LINEAR;
            glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
            BITMAP_t* bitmap=Bitmaps.FindTexture(BITMAP_MAPTILE+texture);
            if(!bitmap || bitmap->Width<=0 || bitmap->Height<=0) return;
            glGetIntegerv(GL_FOG_MODE,&mode);
            glUseProgram(s.id);
            glUniform1i(s.albedo,unit-GL_TEXTURE0);
            glUniform2f(s.texel,1.f/bitmap->Width,1.f/bitmap->Height);
            glUniform3fv(s.eye,1,eye); glUniform3fv(s.sun,1,sun);
            glUniform1f(s.strength,s.amount);
            glUniform1f(s.wetness,rain);
            glUniform1i(s.fog,glIsEnabled(GL_FOG)?1:0);
            glUniform1i(s.fogMode,mode);
            ++s.draws; active=true;
        }
        ~Scope() { if(active) glUseProgram(previous); }
    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
    };
}
