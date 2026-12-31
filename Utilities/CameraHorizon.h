#pragma once
#include <algorithm>
#include <cmath>
namespace CameraHorizon {
struct Point {float x,y;};
inline float Cross(Point a,Point b,Point c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
struct Hull {
 Point p[12];int count=0;
 Point edgeDirection[12];
 float edgeLength[12];
 void Build(const float vertices[5][3]){
  Point sorted[5];for(int i=0;i<5;++i)sorted[i]={vertices[i][0]*.01f,vertices[i][1]*.01f};
  std::sort(sorted,sorted+5,[](Point a,Point b){return a.x<b.x||(a.x==b.x&&a.y<b.y);});
  count=0;
  for(int i=0;i<5;++i){while(count>=2&&Cross(p[count-2],p[count-1],sorted[i])<=0)--count;p[count++]=sorted[i];}
  int lower=count;
  for(int i=3;i>=0;--i){while(count>lower&&Cross(p[count-2],p[count-1],sorted[i])<=0)--count;p[count++]=sorted[i];}
  if(count>1)--count;
  for(int i=0;i<count;++i){
   const Point a=p[i],b=p[(i+1)%count];
   const float dx=b.x-a.x,dy=b.y-a.y;
   edgeDirection[i]={dx,dy};
   edgeLength[i]=std::sqrt(dx*dx+dy*dy);
  }
 }
 bool Contains(float x,float y,float legacyRange)const{
  if(count<3)return true;
  // Whole 16x16 object blocks need their half-width, not just their centre.
  float margin=legacyRange<=-180.f?12.f:1.5f+(std::max)(0.f,-legacyRange)*.025f;
  for(int i=0;i<count;++i){
   const Point origin=p[i],direction=edgeDirection[i];
   const float side=direction.x*(y-origin.y)-direction.y*(x-origin.x);
   if(side < -margin*edgeLength[i])return false;
  }
  return true;
 }
};
inline float WideViewDistanceScale(float viewScale, float fieldOfView)
{
    constexpr float originalMaxFov = 63.0f;
    constexpr float wideMaxFov = 73.5f;
    const float progress = (std::max)(0.0f, (std::min)(1.0f,
        (fieldOfView - originalMaxFov) / (wideMaxFov - originalMaxFov)));
    return viewScale * (1.0f - 0.16f * progress);
}
inline float CullDistance(float farPlane,float viewScale){return farPlane*viewScale*1.10f;}
inline void FogRange(float farPlane,float viewScale,float weather,int startPercent,int endPercent,float& start,float& end){
 float distance=farPlane*viewScale;
 float a=(std::max)(.35f,(std::min)(.65f,startPercent*.01f));
 float b=(std::max)(a+.12f,(std::min)(.90f,endPercent*.01f));
 start=distance*a*(1.f-weather*.30f);end=distance*b*(1.f-weather*.18f);
}
}
