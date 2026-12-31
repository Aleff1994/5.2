#pragma once
#include <chrono>
#include <cstdio>
#include <algorithm>
namespace JointUpdateProfile {
struct Entry {int type=0,subtype=0;unsigned calls=0;double ms=0;};
struct State {bool active=false;unsigned next=0,allocations=0,failed=0;unsigned long long scans=0; double searchMs=0, failedSearchMs=0; unsigned maxScan=0; unsigned particleFullSkips=0; unsigned long long particleSlotsScanned=0; double particleSearchMs=0;int count=0;Entry entries[64]{};};
inline State& Get(){static State s;return s;}
inline void Begin(unsigned now,bool enabled){
 auto& s=Get();s.active=false;
 if(!enabled || (s.next && static_cast<int>(now-s.next)<0))return;
 s=State{};s.active=true;s.next=now+5000;
}
inline void Allocation(unsigned scans, bool reserved, std::chrono::steady_clock::time_point start)
{
    auto& state = Get();
    if (!state.active)
        return;
    const double milliseconds = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    ++state.allocations;
    state.scans += scans;
    state.maxScan = (std::max)(state.maxScan, scans);
    state.searchMs += milliseconds;
    if (!reserved)
    {
        ++state.failed;
        state.failedSearchMs += milliseconds;
    }
}
inline void ParticleSearch(unsigned slots, std::chrono::steady_clock::time_point start)
{
    auto& state = Get();
    if (!state.active)
        return;
    state.particleSlotsScanned += slots;
    state.particleSearchMs += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
}

class Scope {
 bool active;int type,subtype;std::chrono::steady_clock::time_point start;
public:
 Scope(int t,int sub):active(Get().active),type(t),subtype(sub){if(active)start=std::chrono::steady_clock::now();}
 ~Scope(){
  if(!active)return;
  const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  auto& s=Get();int index=0;
  for(;index<s.count;++index)if(s.entries[index].type==type && s.entries[index].subtype==subtype)break;
  if(index==s.count){if(s.count<63){++s.count;s.entries[index].type=type;s.entries[index].subtype=subtype;}else{index=63;s.entries[index].type=-1;s.entries[index].subtype=-1;}}
  ++s.entries[index].calls;s.entries[index].ms+=ms;
 }
};
inline void End(unsigned now,int world,int activeEnd){
 auto& s=Get();if(!s.active)return;s.active=false;
 FILE* log=std::fopen("JointUpdateProfile.log","a");if(!log)return;
 const int count=s.count+(s.entries[63].calls?1:0);
 std::sort(s.entries,s.entries+count,[](const Entry& a,const Entry& b){return a.ms>b.ms;});
 double total=0;unsigned calls=0;for(int i=0;i<count;++i){total+=s.entries[i].ms;calls+=s.entries[i].calls;}
 std::fprintf(log,"Time=%u World=%d Summary=1 ActiveEnd=%d Updated=%u UpdateCallsMs=%.3f AllocationAttempts=%u ReservedFailures=%u ScannedSlots=%llu MaxScan=%u SearchMs=%.3f FailedSearchMs=%.3f ParticleSearchMs=%.3f ParticleSlotsScanned=%llu ParticleFullSkips=%u\n",now,world,activeEnd,calls,total,s.allocations,s.failed,s.scans,s.maxScan,s.searchMs,s.failedSearchMs,s.particleSearchMs,s.particleSlotsScanned,s.particleFullSkips);
 for(int i=0;i<count && i<8;++i)std::fprintf(log,"Time=%u Rank=%d Type=%d SubType=%d Calls=%u UpdateMs=%.3f\n",now,i+1,s.entries[i].type,s.entries[i].subtype,s.entries[i].calls,s.entries[i].ms);
 std::fclose(log);
}
}
