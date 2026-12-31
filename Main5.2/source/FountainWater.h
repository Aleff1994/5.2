#pragma once
#include "ObjectWaterMaterial.h"
#include <cmath>
namespace FountainWater {
inline bool IsModel(const BMD& b,int mesh,const char* path){
 return mesh==3&&b.NumMeshs==4&&b.NumBones==8&&path&&
 (_stricmp(path,"Data\\Object7\\water.jpg")==0||_stricmp(path,"Object7\\water.jpg")==0);
}
inline void JetPoint(const float* start,const float* end,float t,float seconds,float* p){
 p[0]=start[0]+(end[0]-start[0])*t+sinf(seconds*3.f+t*8.f)*1.2f*sinf(t*3.14159265f);
 p[1]=start[1]+(end[1]-start[1])*t+cosf(seconds*2.7f+t*7.f)*1.2f*sinf(t*3.14159265f);
 p[2]=start[2]+(end[2]-start[2])*t*t;
}
inline bool Render(BMD& b,int mesh,GLuint texture,float alpha,float seconds,const float* eye,const char* path){
 if(!IsModel(b,mesh,path))return false;
 static DWORD read=0;static bool enabled=true;DWORD now=GetTickCount();
 if(!read||now-read>=1000){enabled=GetPrivateProfileIntA("WaterVisual","FountainFlow",1,".\\config.ini")!=0;read=now;}
 if(!enabled)return false;
 Mesh_t& m=b.Meshs[mesh];float end[3]={};int count=0;
 for(int v=0;v<m.NumVertices;++v)if(m.Vertices[v].Node==3){for(int c=0;c<3;++c)end[c]+=VertexTransform[mesh][v][c];++count;}
 if(!count)return false;
 for(int c=0;c<3;++c)end[c]/=count;
 float zero[3]={},start[3];b.TransformPosition(BoneTransform[2],zero,start);
 // Reject unexpected/custom geometry rather than drawing a jet through stone.
 if(start[2]-end[2]<10.f||start[2]-end[2]>250.f)return false;
 glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|GL_POLYGON_BIT|GL_LINE_BIT|GL_POINT_BIT);
 glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
 BindTexture(texture);
 {
  ObjectWaterMaterial::Scope water(true,path,seconds,eye);water.ApplyBlend();
  glColor4f(1,1,1,alpha);glBegin(GL_TRIANGLES);
  for(int t=0;t<m.NumTriangles;++t){Triangle_t& tri=m.Triangles[t];bool pool=true;
   for(int k=0;k<3;++k)if(tri.VertexIndex[k]<0||tri.VertexIndex[k]>=m.NumVertices||m.Vertices[tri.VertexIndex[k]].Node!=3)pool=false;
   if(!pool)continue;
   for(int k=0;k<3;++k){int v=tri.VertexIndex[k],uv=tri.TexCoordIndex[k];if(uv>=0&&uv<m.NumTexCoords)glTexCoord2f(m.TexCoords[uv].TexCoordU,m.TexCoords[uv].TexCoordV);glVertex3fv(VertexTransform[mesh][v]);}
  }
  glEnd();
 }
 glDisable(GL_TEXTURE_2D);
 const float dx=end[0]-eye[0],dy=end[1]-eye[1];int segments=dx*dx+dy*dy>1200.f*1200.f?10:18;
 const float scale=(std::max)(.3f,b.BodyScale);
 for(int j=0;j<segments;++j){glBegin(GL_QUAD_STRIP);
  for(int k=0;k<=8;++k){float angle=k*6.2831853f/8.f;
   for(int side=0;side<2;++side){float t=(j+side)/(float)segments,p[3];JetPoint(start,end,t,seconds,p);
    float radius=scale*(1.7f+1.5f*t+.35f*sinf(seconds*7.f-t*22.f));
    float light=.45f+.35f*(.5f+.5f*cosf(angle));
    glColor4f(light*.72f,light*.90f,light,.26f*alpha);
    glVertex3f(p[0]+cosf(angle)*radius,p[1]+sinf(angle)*radius,p[2]);
   }
  }glEnd();
 }
 // Analytic drops and impact rings have fixed bounds and no particle allocations.
 glBegin(GL_LINES);
 for(int i=0;i<16;++i){float t=fmodf(seconds*(.85f+(i%3)*.06f)+i*.0618f,1.f),p[3];JetPoint(start,end,t,seconds,p);
  float offset=sinf(i*2.4f)*scale*(2.f+t*3.f);glColor4f(.65f,.83f,.9f,.35f*alpha);
  glVertex3f(p[0]+offset,p[1]+cosf(i*1.7f)*offset,p[2]);glVertex3f(p[0]+offset,p[1]+cosf(i*1.7f)*offset,p[2]-scale*(2.f+t*3.f));
 }glEnd();
 for(int ring=0;ring<3;++ring){float age=fmodf(seconds*.72f+ring/3.f,1.f),radius=(3.f+age*27.f)*scale;
  glColor4f(.57f,.76f,.82f,(1.f-age)*.23f*alpha);glBegin(GL_LINE_LOOP);
  for(int k=0;k<36;++k){float a=k*6.2831853f/36.f;glVertex3f(end[0]+cosf(a)*radius,end[1]+sinf(a)*radius,end[2]+2.f*scale);}
  glEnd();
 }
 glPopAttrib();return true;
}
}
