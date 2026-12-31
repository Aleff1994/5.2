#pragma once
#include <string>
#include <set>
#include <cstring>
#include <cctype>
#include <algorithm>
// Only environmental mesh textures. Effects, magic barriers, equipment and terrain are excluded.
namespace ObjectWaterMaterial {
inline bool TextureIsWater(const char* path){
 if(!path)return false;if(_strnicmp(path,"Data\\",5)==0||_strnicmp(path,"Data/",5)==0)path+=5;
 if(_strnicmp(path,"Object",6)!=0)return false;
 char name[256]={};unsigned n=0;for(;path[n]&&n<255;++n)name[n]=static_cast<char>(tolower(static_cast<unsigned char>(path[n])));
 // This atlas belongs to the stone statue, not the fountain water mesh.
 if(strstr(name,"reagon_waterspout"))return false;
 return strstr(name,"water")!=nullptr||strstr(name,"river")!=nullptr||strstr(name,"os3atw01")!=nullptr;
}
struct Program{GLuint id=0;GLint time=-1,eye=-1,sky=-1,texture=-1,fog=-1,mode=-1,bed=-1,opacity=-1;bool tried=false;};
inline Program& GetProgram(){
 static Program p;if(p.tried)return p;p.tried=true;if(!GLEW_VERSION_2_0)return p;
 const char* vs=R"GLSL(#version 120
varying vec3 position;varying vec2 uv;varying vec4 tint;varying float fogDistance;
void main(){position=gl_Vertex.xyz;uv=gl_MultiTexCoord0.xy;tint=gl_Color;fogDistance=abs((gl_ModelViewMatrix*gl_Vertex).z);gl_Position=ftransform();}
)GLSL";
 const char* fs=R"GLSL(#version 120
uniform int fogEnabled;uniform float waterOpacity;uniform int surfaceMode;uniform int bedEnabled;uniform float seconds;uniform vec3 eyePosition,skyColor;uniform sampler2D waterTexture;
varying vec3 position;varying vec2 uv;varying vec4 tint;varying float fogDistance;
void main(){
 vec3 crossNormal=cross(dFdx(position),dFdy(position));vec3 normal=crossNormal/max(length(crossNormal),.00001);
 vec3 view=normalize(eyePosition-position+vec3(0,0,.001));if(dot(normal,view)<0.0)normal=-normal;
 float vertical=surfaceMode==1?0.0:(surfaceMode==2?1.0:1.0-smoothstep(.35,.85,abs(normal.z)));
 float a=dot(position.xy,vec2(.012,.007))+seconds*.85;
 float b=dot(position.xy,vec2(-.019,.023))-seconds*1.15;
 vec2 slope=vec2(.11,.064)*cos(a)+vec2(-.057,.069)*cos(b);
 vec3 surfaceNormal=normalize(vec3(-slope,1.0));
 float fresnel=.02+.98*pow(1.0-clamp(dot(surfaceNormal,view),0.0,1.0),5.0);
 vec3 horizon=skyColor*.85+vec3(.10,.12,.13);
 vec3 sky=mix(horizon,skyColor,clamp(reflect(-view,surfaceNormal).z,0.0,1.0));
 float detail=.38+.16*sin(a*.43+b*.67+seconds*.18)+.10*length(slope);
 float light=clamp(dot(tint.rgb,vec3(.299,.587,.114)),.60,1.1);
 vec3 body=mix(vec3(.045,.17,.19),vec3(.095,.32,.34),detail);
 vec3 surface=mix(body*light,sky,fresnel*.72);
 // World-space downward motion avoids changing speed with FPS or model UV scale.
 float streak=sin(dot(position.xy,vec2(.09,.067))+sin(position.z*.014+seconds*1.8));
 float turbulence=.5+.5*sin(position.z*.035+seconds*4.3+streak*2.2);
 vec2 warp=vec2(streak*.009,turbulence*.006);
 vec4 source=texture2D(waterTexture,uv+warp);
 float foam=clamp(dot(source.rgb,vec3(.299,.587,.114))*.65+turbulence*.20,0.0,.85);
 vec3 falling=mix(vec3(.10,.26,.31),vec3(.70,.83,.86),foam)*(.65+.35*light);
 // A restrained moving micro-ripple and authored texture modulation keep pools from looking flat.
 float luminance=dot(source.rgb,vec3(.299,.587,.114));
 float fine=.5+.5*sin(position.x*.065+position.y*.047+seconds*1.6+sin(position.y*.031-seconds));
 surface*=.90+.16*fine+.18*luminance;
 surface+=vec3(.065,.10,.105)*pow(max(0.0,sin(a*2.4-b*1.6)),12.0)*(.3+.7*luminance);

 // Keep the bed stationary while surface crests follow the authored scrolling UV.
 // Integer texture periods preserve the legacy stream's seamless wrap.
 float current=.5+.5*sin(uv.y*18.8495559+sin(uv.x*12.5663706)*.65);
 float crossing=.5+.5*sin(uv.y*31.4159265-uv.x*6.2831853+seconds*.7);
 float crest=pow(current,7.0)*(.35+.65*luminance);
 surface*=.87+.19*crossing;
 surface+=vec3(.12,.19,.20)*crest;
 falling+=vec3(.10,.14,.15)*pow(current,5.0)*(.3+.7*luminance);
 vec3 color=mix(surface,falling,vertical);
 // Preserve cutout/transparent silhouettes and authored channels.
 float alpha=source.a*tint.a*mix(waterOpacity,.70,vertical);
 if(fogEnabled!=0 && gl_Fog.end>gl_Fog.start){float fog=clamp((gl_Fog.end-fogDistance)/(gl_Fog.end-gl_Fog.start),0.0,1.0);color=mix(gl_Fog.color.rgb,color,fog);}
 gl_FragColor=vec4(color,alpha);
}
)GLSL";
 auto compile=[](GLenum kind,const char* source)->GLuint{GLuint s=glCreateShader(kind);glShaderSource(s,1,&source,NULL);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[2048]={};glGetShaderInfoLog(s,sizeof(log),NULL,log);FILE* f=fopen("ObjectWater.log","a");if(f){fprintf(f,"compile: %s\n",log);fclose(f);}glDeleteShader(s);return 0;}return s;};
 GLuint v=compile(GL_VERTEX_SHADER,vs),f=compile(GL_FRAGMENT_SHADER,fs);if(v&&f){p.id=glCreateProgram();glAttachShader(p.id,v);glAttachShader(p.id,f);glLinkProgram(p.id);GLint ok=0;glGetProgramiv(p.id,GL_LINK_STATUS,&ok);if(!ok){glDeleteProgram(p.id);p.id=0;}}
 if(v)glDeleteShader(v);if(f)glDeleteShader(f);
 if(p.id){p.time=glGetUniformLocation(p.id,"seconds");p.eye=glGetUniformLocation(p.id,"eyePosition");p.sky=glGetUniformLocation(p.id,"skyColor");p.texture=glGetUniformLocation(p.id,"waterTexture");p.fog=glGetUniformLocation(p.id,"fogEnabled");p.mode=glGetUniformLocation(p.id,"surfaceMode");p.bed=glGetUniformLocation(p.id,"bedEnabled");p.opacity=glGetUniformLocation(p.id,"waterOpacity");}
 return p;
}
class Scope{GLint previous=0,oldSrc=GL_ONE,oldDst=GL_ZERO;GLboolean oldBlend=GL_FALSE,oldDepth=GL_TRUE;bool active=false,blendApplied=false;public:
 Scope(bool eligible,const char* filename,float seconds,const float* eye){
 if(!eligible||!TextureIsWater(filename))return;
 static DWORD last=0;static bool enabled=false,bedEnabled=false;static float opacity=.40f;DWORD now=GetTickCount();if(!last||now-last>=1000){last=now;enabled=GetPrivateProfileIntA("WaterVisual","WorldMaterial",0,".\\config.ini")!=0;bedEnabled=false;int value=GetPrivateProfileIntA("WaterVisual","SurfaceOpacity",40,".\\config.ini");value=value<15?15:value>80?80:value;opacity=value*.01f;}
 if(!enabled)return;glGetIntegerv(GL_CURRENT_PROGRAM,&previous);if(previous)return;auto& p=GetProgram();if(!p.id)return;
 GLint unit=GL_TEXTURE0;glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);glUseProgram(p.id);glUniform1i(p.texture,unit-GL_TEXTURE0);glUniform1i(p.fog,glIsEnabled(GL_FOG)?1:0);std::string materialName(filename);std::transform(materialName.begin(),materialName.end(),materialName.begin(),[](unsigned char c){return static_cast<char>(tolower(c));});
 int mode=materialName.find("fall")!=std::string::npos||materialName.find("os3atw01")!=std::string::npos?2:1;
 glUniform1f(p.opacity,opacity);glUniform1i(p.mode,mode);glUniform1i(p.bed,bedEnabled?1:0);glUniform1f(p.time,seconds);glUniform3fv(p.eye,1,eye);glUniform3f(p.sky,.28f,.42f,.58f);active=true;
 static std::set<std::string> logged;if(logged.size()<256 && logged.insert(filename).second){FILE* f=fopen("ObjectWater.log","a");if(f){fprintf(f,"material submitted: %s\n",filename);fclose(f);}}
 }
 void ApplyBlend(){if(!active||blendApplied)return;oldBlend=glIsEnabled(GL_BLEND);glGetBooleanv(GL_DEPTH_WRITEMASK,&oldDepth);glGetIntegerv(GL_BLEND_SRC,&oldSrc);glGetIntegerv(GL_BLEND_DST,&oldDst);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);blendApplied=true;}
 ~Scope(){if(blendApplied){glBlendFunc(oldSrc,oldDst);if(!oldBlend)glDisable(GL_BLEND);glDepthMask(oldDepth);}if(active)glUseProgram(previous);}
};
}
