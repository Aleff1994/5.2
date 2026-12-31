#pragma once
#include <vector>
#include <map>
#include <utility>
#include <algorithm>
#include <cstdio>
#include <cstdint>
namespace CrowdSubmissionTrial {
constexpr int LinkedMinMonsters = 10;
constexpr int LinkedMaxMonsters = 24;
class Trial {
    const char* file;
    const bool linkedMesh;
    int minMonsters=0,maxMonsters=0;
    int phase=0,world=-1,minPlayers=0,maxPlayers=0;
    std::uint32_t start=0;
    bool running=false,active=false;
    std::vector<double> times;
    int currentPlayers = 0;
    int currentMonsters = 0;
    std::map<std::pair<int, int>, std::vector<double>> crowdTimes;
    std::vector<double> linkedTimes[LinkedMaxMonsters - LinkedMinMonsters + 1];
    double fpsSum=0;
public:
    explicit Trial(const char* output="CrowdSubmissionWideTrial.log",bool compareLinkedMesh=false):file(output),linkedMesh(compareLinkedMesh){}
    int Mode()const { static const int order[]={0,1,2,2,1,0};static const int linkedOrder[]={0,1,1,0,0,1};return active&&phase<6?(linkedMesh?linkedOrder:order)[phase]:-1; }
    int Completed()const{return phase;}
    void Begin(bool enabled,std::uint32_t now,int map,int players,int monsters=0){
        active=enabled&&phase<6&&map>=0&&(linkedMesh||players>=20);
        if(!active){running=false;return;}
        if(!running||world!=map){
            running=true;world=map;start=now;times.clear();crowdTimes.clear();fpsSum=0;
            minPlayers=maxPlayers=players;minMonsters=maxMonsters=monsters;
            for (auto& bucket : linkedTimes)
                bucket.clear();
        }
        minPlayers=(std::min)(minPlayers,players);maxPlayers=(std::max)(maxPlayers,players);
        minMonsters=(std::min)(minMonsters,monsters);maxMonsters=(std::max)(maxMonsters,monsters);
        currentPlayers = players;
        currentMonsters = monsters;
    }
    void End(std::uint32_t now,double characterMs,double fps){
        if(!active||!running)return;
        const std::uint32_t elapsed=now-start;
        // Discard the first seconds of each phase so the renderer can settle.
        const std::uint32_t warmupMs = linkedMesh ? 2000 : 5000;
        const std::uint32_t phaseMs = linkedMesh ? 6000 : 20000;
        if (elapsed >= warmupMs) {
            times.push_back(characterMs);
            fpsSum += fps;
            if (!linkedMesh)
                crowdTimes[{ currentPlayers, currentMonsters }].push_back(characterMs);
            if (linkedMesh && currentMonsters >= LinkedMinMonsters && currentMonsters <= LinkedMaxMonsters)
                linkedTimes[currentMonsters - LinkedMinMonsters].push_back(characterMs);
        }
        if(elapsed<phaseMs||times.empty())return;
        std::sort(times.begin(),times.end());double sum=0;for(double v:times)sum+=v;
        if(file){FILE* log=std::fopen(file,"a");if(log){
            std::fprintf(log,"Variant=%s Time=%u Phase=%d Mode=%d World=%d MinPlayers=%d MaxPlayers=%d MinMonsters=%d MaxMonsters=%d Samples=%u CharacterMeanMs=%.3f CharacterP95Ms=%.3f FPSMean=%.2f\n",
                linkedMesh?"LinkedMeshArrayBatch":"Wide512_1024_2048",now,phase,Mode(),world,minPlayers,maxPlayers,minMonsters,maxMonsters,(unsigned)times.size(),sum/times.size(),times[(times.size()-1)*95/100],fpsSum/times.size());
            if (linkedMesh) {
                for (int monsters = LinkedMinMonsters; monsters <= LinkedMaxMonsters; ++monsters) {
                    auto& bucket = linkedTimes[monsters - LinkedMinMonsters];
                    if (bucket.empty())
                        continue;
                    std::sort(bucket.begin(), bucket.end());
                    double total = 0;
                    for (double ms : bucket)
                        total += ms;
                    std::fprintf(log,"Time=%u Phase=%d Mode=%d Players=%d Monsters=%d Samples=%u CharacterTotalMs=%.3f CharacterMeanMs=%.3f CharacterP95Ms=%.3f\n",
                        now,phase,Mode(),minPlayers,monsters,(unsigned)bucket.size(),
                        total,total/bucket.size(),bucket[(bucket.size()-1)*95/100]);
                }
            }
            for (auto& entry : crowdTimes) {
                auto& bucket = entry.second;
                std::sort(bucket.begin(), bucket.end());
                double total = 0;
                for (double ms : bucket) total += ms;
                std::fprintf(log,"Time=%u Phase=%d Mode=%d Players=%d Monsters=%d Samples=%u CharacterMeanMs=%.3f CharacterP95Ms=%.3f\n",
                    now,phase,Mode(),entry.first.first,entry.first.second,(unsigned)bucket.size(),
                    total/bucket.size(),bucket[(bucket.size()-1)*95/100]);
            }
            std::fclose(log);
        }}
        ++phase;active=false;running=false;
    }
};
inline Trial& Get(){static Trial trial;return trial;}
inline Trial& LinkedMesh(){
    static Trial trial("LinkedMeshArrayTrialByCount.log",true);
    return trial;
}
}
