#pragma once
#include <cmath>
namespace AnimationFrameStep {
// Discard stall debt: a single rendered frame never advances more than one
// original 25-Hz animation tick. Cooldowns still use real elapsed time.
inline double Seconds(double elapsedMs,int targetFps,double referenceFps){
 if(targetFps<1)targetFps=60;
 double normal=1.0/targetFps;
 if(!std::isfinite(elapsedMs)||elapsedMs<=0.0)return normal<1.0/referenceFps?normal:1.0/referenceFps;
 double seconds=elapsedMs*.001;
 return seconds<1.0/referenceFps?seconds:1.0/referenceFps;
}
inline double Scale(double seconds,double referenceFps){return seconds*referenceFps;}
}
