#pragma once
#include <cmath>
// A threshold already reached in the previous frame is not a new visual event.
// Scope this to monster visuals; leave simulation, network and player clocks alone.
namespace AttackVisualClock {
template<class Clock> class Scope {
 Clock& clock;double previous,current;bool changed;
public:
 Scope(Clock& value,bool enabled):clock(value),previous(value._runvalueback),current(value._runvalue),changed(enabled&&previous<current){
  if(changed)clock._runvalueback=std::nextafter(previous,current);
 }
 ~Scope(){if(changed&&clock._runvalue==current)clock._runvalueback=previous;}
 Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
}
