#pragma once
#include <glm/glm.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "Renderer/Modern/ShaderManager.h"

// Screen passes from the supplied package, over the existing scene color/depth FBO.
namespace ImportedScreenEffects {
struct State {
    ShaderManager manager;
    ShaderProgram *ao=nullptr,*aoBlur=nullptr,*aoComposite=nullptr;
    ShaderProgram *coc=nullptr,*dofBlur=nullptr,*dofComposite=nullptr,*fxaa=nullptr;
    GLuint fbo[5]={},texture[5]={},noise=0;
    int width=0,height=0;
    glm::mat4 projection=glm::mat4(1.f);
    bool ready=false,aoOn=true,dofOn=false,fxaaOn=true;
    DWORD configAt=0,logAt=0,fxaaLogAt=0;
    float kernel[48]={};
    float fxaaSubpixel=.75f,fxaaSharpness=0.f;
};
inline State& Get(){static State state;return state;}
inline void Log(const char* msg){
    static const bool enabled = GetPrivateProfileIntA("Renderer", "Stats", 0, ".\\config.ini") != 0;
    if (!enabled) return;
    FILE* f=fopen("ImportedScreenEffects.log","a");if(f){fprintf(f,"Time=%lu %s\n",GetTickCount(),msg);fclose(f);}}
inline std::string Read(const std::string& path){
    FILE* f=fopen(path.c_str(),"rb");if(!f)return std::string();
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    if(n<=0||n>131072){fclose(f);return std::string();}
    std::string text(n,'\0');size_t got=fread(&text[0],1,n,f);fclose(f);
    return got==static_cast<size_t>(n)?text:std::string();
}
inline ShaderProgram* Load(const char* name){
    std::string root="Data/Shader/Modern/",v=Read(root+name+".vs"),f=Read(root+name+".fs"),error;
    if(v.empty()||f.empty()){Log((std::string("Missing=")+name).c_str());return nullptr;}
    ShaderProgram* p=Get().manager.Create(name,v.c_str(),f.c_str(),error);
    if(!p)Log(error.c_str());return p;
}
inline void ReleaseTargets(){State& s=Get();glDeleteFramebuffers(5,s.fbo);glDeleteTextures(5,s.texture);memset(s.fbo,0,sizeof(s.fbo));memset(s.texture,0,sizeof(s.texture));s.width=s.height=0;}
inline bool Targets(int width,int height){
    State& s=Get();if(s.width==width&&s.height==height)return true;
    ReleaseTargets();s.width=width;s.height=height;
    glGenFramebuffers(5,s.fbo);glGenTextures(5,s.texture);
    for(int i=0;i<5;++i){
        int w=i==4?width:(width>1?width/2:1),h=i==4?height:(height>1?height/2:1);
        glBindTexture(GL_TEXTURE_2D,s.texture[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,w,h,0,GL_RGBA,GL_HALF_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[i]);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,s.texture[i],0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){ReleaseTargets();Log("Fallback=IncompleteEffectFBO");return false;}
    }
    return true;
}
inline bool Initialize(){
    State& s=Get();s.ao=Load("SSAO");s.aoBlur=Load("SSAOBlur");s.aoComposite=Load("SSAOComposite");
    s.coc=Load("DOFConfusion");s.dofBlur=Load("DOFBlur");s.dofComposite=Load("DOFComposite");s.fxaa=Load("FXAA");
    s.ready=s.ao&&s.aoBlur&&s.aoComposite&&s.coc&&s.dofBlur&&s.dofComposite&&s.fxaa;
    if(!s.ready){Log("Fallback=ScreenShaderCompilation");return false;}
    float noise[48];unsigned seed=1729;
    auto rnd=[&](){seed=1664525u*seed+1013904223u;return float((seed>>8)&65535)/65535.f;};
    for(int i=0;i<16;++i){
        glm::vec3 k(rnd()*2.f-1.f,rnd()*2.f-1.f,rnd());k=glm::normalize(k)*rnd();
        float scale=.1f+.9f*(float(i)/15.f)*(float(i)/15.f);k*=scale;
        s.kernel[i*3]=k.x;s.kernel[i*3+1]=k.y;s.kernel[i*3+2]=k.z;
        float a=rnd()*6.2831853f;noise[i*3]=cosf(a);noise[i*3+1]=sinf(a);noise[i*3+2]=0;
    }
    glGenTextures(1,&s.noise);glBindTexture(GL_TEXTURE_2D,s.noise);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB32F,4,4,0,GL_RGB,GL_FLOAT,noise);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    Log("Ready=1 Modules=SSAO,SSAOBlur,SSAOComposite,DOFConfusion,DOFBlur,DOFComposite,FXAA");return true;
}
inline void Shutdown(){State& s=Get();ReleaseTargets();if(s.noise)glDeleteTextures(1,&s.noise);s.noise=0;s.manager.Clear();s.ready=false;s.ao=s.aoBlur=s.aoComposite=s.coc=s.dofBlur=s.dofComposite=s.fxaa=nullptr;}
inline void CaptureProjection(){glGetFloatv(GL_PROJECTION_MATRIX,&Get().projection[0][0]);}
inline void Config(){State& s=Get();DWORD now=GetTickCount();if(s.configAt&&now-s.configAt<1000)return;s.configAt=now;
    s.aoOn=GetPrivateProfileIntA("ImportedShaderPack","SSAO",1,".\\config.ini")!=0;
    s.dofOn=GetPrivateProfileIntA("ImportedShaderPack","DOF",0,".\\config.ini")!=0;
    s.fxaaOn=GetPrivateProfileIntA("ImportedShaderPack","FXAA",1,".\\config.ini")!=0;
    const int subpixel=GetPrivateProfileIntA("ImportedShaderPack","FXAASubpixel",75,".\\config.ini");
    const int sharpness=GetPrivateProfileIntA("ImportedShaderPack","FXAASharpness",0,".\\config.ini");
    s.fxaaSubpixel=(subpixel<0?0:subpixel>100?100:subpixel)*.01f;
    s.fxaaSharpness=(sharpness<0?0:sharpness>25?25:sharpness)*.01f;
}
inline void Tex(ShaderProgram* p,const char* name,int unit,GLuint id){p->SetInt(name,unit);glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,id);}
inline void V2(ShaderProgram* p,const char* name,float x,float y){GLint loc=p->GetUniformLocation(name);if(loc>=0)glUniform2f(loc,x,y);}
inline void Quad(){glDrawArrays(GL_TRIANGLE_STRIP,0,4);}
inline void Focus(ShaderProgram* p){
    p->SetMatrix4("u_Projection",&Get().projection[0][0]);
    p->SetFloat("u_FocalDistance",1200.f);p->SetFloat("u_FocalRange",650.f);
    p->SetFloat("u_NearMaxBlur",0.f);p->SetFloat("u_NearBlurRange",1000.f);
    p->SetFloat("u_FarMaxBlur",.25f);p->SetFloat("u_FarBlurRange",2200.f);
    p->SetInt("u_NearEnabled",0);p->SetInt("u_FarEnabled",1);p->SetInt("u_AutoFocus",1);
}
inline GLuint Apply(GLuint sceneFBO,GLuint sceneColor,GLuint depth,int width,int height){
    State& s=Get();Config();if(!s.ready||(!s.aoOn&&!s.dofOn))return sceneColor;
    if(fabsf(s.projection[3][3])>.001f){
        if(GetTickCount()-s.logAt>=5000){Log("SkippedSSAOAndDOF=ProjectionNotPerspective");s.logAt=GetTickCount();}
        return sceneColor;
    }
    if(!Targets(width,height))return sceneColor;
    int w=width>1?width/2:1,h=height>1?height/2:1;
    if(s.aoOn){
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[0]);glViewport(0,0,w,h);s.ao->Bind();
        Tex(s.ao,"u_Depth",0,depth);Tex(s.ao,"u_Noise",1,s.noise);
        s.ao->SetMatrix4("u_Projection",&s.projection[0][0]);glm::mat4 inv=glm::inverse(s.projection);s.ao->SetMatrix4("u_ProjInverse",&inv[0][0]);
        glUniform3fv(s.ao->GetUniformLocation("u_Kernel[0]"),16,s.kernel);
        V2(s.ao,"u_TexelSize",1.f/width,1.f/height);V2(s.ao,"u_NoiseScale",w/4.f,h/4.f);
        s.ao->SetFloat("u_Radius",65.f);s.ao->SetFloat("u_Bias",1.2f);s.ao->SetFloat("u_Strength",.45f);Quad();
        s.aoBlur->Bind();V2(s.aoBlur,"u_TexelSize",1.f/w,1.f/h);
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[1]);Tex(s.aoBlur,"u_AOTexture",0,s.texture[0]);V2(s.aoBlur,"u_Direction",1,0);Quad();
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[0]);Tex(s.aoBlur,"u_AOTexture",0,s.texture[1]);V2(s.aoBlur,"u_Direction",0,1);Quad();
        glBindFramebuffer(GL_FRAMEBUFFER,sceneFBO);glViewport(0,0,width,height);s.aoComposite->Bind();Tex(s.aoComposite,"u_AOTexture",0,s.texture[0]);
        glEnable(GL_BLEND);glBlendFunc(GL_ZERO,GL_SRC_COLOR);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);Quad();glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDisable(GL_BLEND);
    }
    if(s.dofOn){
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[2]);glViewport(0,0,w,h);s.coc->Bind();
        Tex(s.coc,"u_SceneTexture",0,sceneColor);Tex(s.coc,"u_DepthTexture",1,depth);Focus(s.coc);Quad();
        s.dofBlur->Bind();s.dofBlur->SetInt("u_SampleCount",4);V2(s.dofBlur,"u_TexelSize",1.f/w,1.f/h);
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[3]);Tex(s.dofBlur,"u_SourceTexture",0,s.texture[2]);V2(s.dofBlur,"u_Direction",1,0);Quad();
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[2]);Tex(s.dofBlur,"u_SourceTexture",0,s.texture[3]);V2(s.dofBlur,"u_Direction",0,1);Quad();
        glBindFramebuffer(GL_FRAMEBUFFER,s.fbo[4]);glViewport(0,0,width,height);s.dofComposite->Bind();
        Tex(s.dofComposite,"u_SceneTexture",0,sceneColor);Tex(s.dofComposite,"u_BlurTexture",1,s.texture[2]);Tex(s.dofComposite,"u_DepthTexture",2,depth);Focus(s.dofComposite);Quad();
    }
    if(GetTickCount()-s.logAt>=5000){char text[128]={};sprintf_s(text,"DrawnSSAO=%d DrawnDOF=%d Width=%d Height=%d",s.aoOn?1:0,s.dofOn?1:0,width,height);Log(text);s.logAt=GetTickCount();}
    return s.dofOn?s.texture[4]:sceneColor;
}
inline bool FXAA(GLuint scene,int width,int height){State& s=Get();Config();if(!s.ready||!s.fxaaOn)return false;
    s.fxaa->Bind();Tex(s.fxaa,"u_SceneTexture",0,scene);V2(s.fxaa,"u_TexelSize",1.f/width,1.f/height);
    s.fxaa->SetFloat("u_EdgeThreshold",.125f);s.fxaa->SetFloat("u_EdgeThresholdMin",.0625f);
    s.fxaa->SetFloat("u_SubpixelQuality",s.fxaaSubpixel);s.fxaa->SetFloat("u_Sharpness",s.fxaaSharpness);Quad();
    if(GetTickCount()-s.fxaaLogAt>=5000){char report[160]={};sprintf_s(report,"DrawnFXAA=1 Width=%d Height=%d Subpixel=%.2f Sharpness=%.2f",width,height,s.fxaaSubpixel,s.fxaaSharpness);Log(report);s.fxaaLogAt=GetTickCount();}return true;
}
}
