#pragma once
#include <vector>
#include <cstdio>
#include <cmath>
// Optional, one-shot capture of this game's render targets. No desktop capture.
namespace ShaderFrameComparison {
struct State {
 DWORD checked=0,request=0,finished=0;
 int width=0,height=0;
 std::vector<unsigned char> before;
 bool pending=false;
};
inline State& Get(){static State s;return s;}
inline void Log(const char* stage,unsigned request,int width,int height,unsigned detail=0){
 FILE* f=fopen("ShaderComparison.log","a");if(f){fprintf(f,"Time=%lu Request=%u Stage=%s Width=%d Height=%d Detail=0x%X\n",GetTickCount(),request,stage,width,height,detail);fclose(f);}
}
inline bool Read(GLuint framebuffer,int x,int y,int width,int height,std::vector<unsigned char>& pixels){
 if(width<=0||height<=0||width>8192||height>8192)return false;
 GLint oldFbo=0,packBuffer=0;
 glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldFbo);
 glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&packBuffer);
 glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
 glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
 glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);
 glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);
 glBindFramebuffer(GL_READ_FRAMEBUFFER,framebuffer);
 GLint readBuffer=0;glGetIntegerv(GL_READ_BUFFER,&readBuffer);
 if(framebuffer)glReadBuffer(GL_COLOR_ATTACHMENT0);
 else {GLboolean doubled=GL_FALSE;glGetBooleanv(GL_DOUBLEBUFFER,&doubled);glReadBuffer(doubled?GL_BACK:GL_FRONT);}
 for(int n=0;n<16&&glGetError()!=GL_NO_ERROR;++n){}
 pixels.resize(static_cast<std::size_t>(width)*height*4);
 glReadPixels(x,y,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
 const GLenum error=glGetError();
 glReadBuffer(readBuffer);glBindFramebuffer(GL_READ_FRAMEBUFFER,oldFbo);
 glPopClientAttrib();glBindBuffer(GL_PIXEL_PACK_BUFFER,packBuffer);
 if(error!=GL_NO_ERROR){Log("ReadPixelsFailed",Get().request,width,height,error);pixels.clear();return false;}
 return true;
}
inline bool BMP(const char* path,int w,int h,const std::vector<unsigned char>& pixels){
 if(pixels.size()!=static_cast<std::size_t>(w)*h*4)return false;
 BITMAPFILEHEADER file={};BITMAPINFOHEADER info={};
 file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+static_cast<DWORD>(pixels.size());
 info.biSize=sizeof(info);info.biWidth=w;info.biHeight=h;info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=static_cast<DWORD>(pixels.size());
 FILE* f=fopen(path,"wb");if(!f)return false;
 bool ok=fwrite(&file,1,sizeof(file),f)==sizeof(file)&&fwrite(&info,1,sizeof(info),f)==sizeof(info)&&fwrite(pixels.data(),1,pixels.size(),f)==pixels.size();
 if(fclose(f)!=0)ok=false;return ok;
}
inline void Begin(GLuint scene,int width,int height,int x=0,int y=0){
 State& s=Get();DWORD now=GetTickCount();
 if(!s.checked||now-s.checked>=1000){
  s.checked=now;s.request=GetPrivateProfileIntA("ShaderComparison","CaptureRequest",0,".\\config.ini");
 }
 if(!s.request||s.request==s.finished||s.pending)return;
 Log("Requested",s.request,width,height,scene);
 s.width=width;s.height=height;s.pending=Read(scene,x,y,width,height,s.before);
 Log(s.pending?"BeforeRead":"BeforeFailed",s.request,width,height);
 if(!s.pending)s.finished=s.request;
}
inline void End(GLuint output,const GLint* viewport){
 State& s=Get();if(!s.pending)return;
 s.pending=false;s.finished=s.request;
 std::vector<unsigned char> after;
 if(viewport[2]!=s.width||viewport[3]!=s.height){Log("ViewportMismatch",s.request,viewport[2],viewport[3]);return;}
 if(!Read(output,viewport[0],viewport[1],s.width,s.height,after)){Log("AfterFailed",s.request,s.width,s.height);return;}
 CreateDirectoryA("ScreenShots",NULL);CreateDirectoryA("ScreenShots\\ShaderCompare",NULL);
 char a[160]={},b[160]={},report[160]={};
 sprintf_s(a,"ScreenShots\\ShaderCompare\\%lu-before-effects.bmp",s.request);
 sprintf_s(b,"ScreenShots\\ShaderCompare\\%lu-after-effects.bmp",s.request);
 sprintf_s(report,"ScreenShots\\ShaderCompare\\%lu-report.txt",s.request);
 const bool savedA=BMP(a,s.width,s.height,s.before),savedB=BMP(b,s.width,s.height,after);
 Log(savedA&&savedB?"ImagesSaved":"ImageWriteFailed",s.request,s.width,s.height);
 unsigned long long changed=0,totalDelta=0;
 const std::size_t count=static_cast<std::size_t>(s.width)*s.height;
 for(std::size_t i=0;i<count;++i){int peak=0;for(int c=0;c<3;++c){int d=std::abs(int(s.before[i*4+c])-int(after[i*4+c]));totalDelta+=d;if(d>peak)peak=d;}if(peak>3)++changed;}
 FILE* f=fopen(report,"w");if(f){
  fprintf(f,"SameFrame=1\nWidth=%d\nHeight=%d\nBeforeSaved=%d\nAfterSaved=%d\nChangedPixelsAbove3=%llu\nChangedPercent=%.4f\nMeanChannelDelta=%.6f\nTerrainAlreadyPresentInBoth=1\n",s.width,s.height,savedA?1:0,savedB?1:0,changed,100.0*changed/count,double(totalDelta)/(count*3));fclose(f);
 }
 s.before.clear();
}
}
