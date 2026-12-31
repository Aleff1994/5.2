#pragma once
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstdint>
namespace JointBatchTrial {
class Trial {
    const char* file;
    int phase=0,world=-1,minPlayers=0,maxPlayers=0;
    std::uint32_t start=0;
    bool running=false,active=false;
    std::vector<double> times;
    double fpsSum=0;
public:
    explicit Trial(const char* output="JointBatchTrial.log"):file(output){}
    int Mode()const { static const int order[]={0,1,1,0};return active&&phase<4?order[phase]:-1; }
    int Completed()const{return phase;}
    void Begin(bool enabled,std::uint32_t now,int map,int players){
        active=enabled&&phase<4&&map>=0&&players>=100;
        if(!active){running=false;return;}
        if(!running||world!=map){
            running=true;world=map;start=now;times.clear();fpsSum=0;
            minPlayers=maxPlayers=players;
        }
        minPlayers=(std::min)(minPlayers,players);maxPlayers=(std::max)(maxPlayers,players);
    }
    void End(std::uint32_t now,double characterMs,double fps){
        if(!active||!running)return;
        const std::uint32_t elapsed=now-start;
        // Exclude five seconds after each route change for warm-up.
        if(elapsed>=5000){times.push_back(characterMs);fpsSum+=fps;}
        if(elapsed<20000||times.empty())return;
        std::sort(times.begin(),times.end());double sum=0;for(double v:times)sum+=v;
        if(file){FILE* log=std::fopen(file,"a");if(log){
            std::fprintf(log,"Time=%u Phase=%d Mode=%d World=%d MinActiveEnd=%d MaxActiveEnd=%d Samples=%u JointRenderMeanMs=%.3f JointRenderP95Ms=%.3f FPSMean=%.2f\n",
                now,phase,Mode(),world,minPlayers,maxPlayers,(unsigned)times.size(),sum/times.size(),times[(times.size()-1)*95/100],fpsSum/times.size());
            std::fclose(log);
        }}
        ++phase;active=false;running=false;
    }
};
inline Trial& Get(){static Trial trial;return trial;}
}
