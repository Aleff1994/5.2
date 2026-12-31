#pragma once
#include <cmath>
namespace KundunVisualSchedule {
// Four follow-up dragons at native ticks 6..9, independent of rendering FPS.
template<class Emit> inline void Sweep(double remaining,int& nextTick,Emit emit){
 if(!std::isfinite(remaining))return;
 double elapsed=30.0-remaining;
 if(elapsed<0.0)return;
 int last=elapsed>=9.0?9:static_cast<int>(std::floor(elapsed+1e-6));
 while(nextTick<=last && nextTick<=9){if(nextTick>=6)emit(nextTick);++nextTick;}
}
}
