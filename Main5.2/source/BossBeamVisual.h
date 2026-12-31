#pragma once
#include <cmath>
namespace BossBeamVisual {
struct FrameGate {
 int world=-1,model=-1,action=-1;double previous=-1.;bool fired=false;
 bool Once(int map,int type,int currentAction,double frame,int attackAction,double threshold){
  if(!std::isfinite(frame)){previous=-1.;fired=false;return false;}
  if(world!=map||model!=type||action!=currentAction||frame+1e-6<previous)fired=false;
  world=map;model=type;action=currentAction;previous=frame;
  if(currentAction!=attackAction){fired=false;return false;}
  if(!fired&&frame>=threshold){fired=true;return true;}
  return false;
 }
};
inline float OverlapGain(float width,float spacing,int segments){
 if(!std::isfinite(width)||!std::isfinite(spacing)||width<=0.f||spacing<=0.f||segments<=1)return 1.f;
 float overlap=width/spacing;if(overlap<1.f)overlap=1.f;if(overlap>segments)overlap=(float)segments;
 return 1.f/overlap;
}
inline float Rotation(float base,double remaining,double lifetime,int segment){
 double age=lifetime-remaining;if(!std::isfinite(age)||age<0.)age=0.;if(age>lifetime)age=lifetime;
 return base-static_cast<float>(2.*age)-.1f*(segment+1);
}
inline bool SuppressRemoteDecoration(bool remotePlayer,bool formation,float fps){return remotePlayer&&!formation&&fps>0.f&&fps<58.f;}
}
