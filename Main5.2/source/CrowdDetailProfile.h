#pragma once
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <map>
#include <utility>

// Sample only the existing one-frame-per-five-seconds character measurement.
// Timings are inclusive, may overlap, and must not be added to character CPU time.
namespace CrowdDetailProfile {
enum Category { WingLink, OtherLink, ClothSimulation, ClothRender, BoneAnimation, VertexTransform, MeshRender, ShadowRender, MeshPreparation, MeshSubmission, VertexUpload, OpaqueGpu, Count };
struct State {
    bool active=false;
    unsigned opaqueGpuDraws=0;
    std::array<double,Count> milliseconds{};
    std::array<unsigned,Count> calls{};
    std::map<std::pair<std::uintptr_t, int>, unsigned> opaqueMeshGroups;
};
inline State& Get(){static State state;return state;}
inline void Begin(bool active){Get()=State{};Get().active=active;}
class Scope {
    Category category;
    bool active;
    std::chrono::steady_clock::time_point start;
public:
    explicit Scope(Category value):category(value),active(Get().active) {
        if(active)start=std::chrono::steady_clock::now();
    }
    ~Scope(){Finish();}
    void Finish(){
        if(!active)return;
        active=false;
        auto& state=Get();
        state.milliseconds[category]+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        ++state.calls[category];
    }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
inline void End(unsigned long tick,int world,int players,float fps){
    auto& state=Get();
    if(!state.active)return;
    state.active=false;
    FILE* file=std::fopen("CrowdDetail.log","a");
    if(!file)return;
    std::fprintf(file,"Time=%lu World=%d Players=%d FPS=%.2f Inclusive=1 WingLinkMs=%.3f WingLinkCalls=%u OtherLinkMs=%.3f OtherLinkCalls=%u ClothSimMs=%.3f ClothSimCalls=%u ClothRenderMs=%.3f ClothRenderCalls=%u BoneMs=%.3f BoneCalls=%u SkinMs=%.3f SkinCalls=%u MeshMs=%.3f MeshCalls=%u ShadowMs=%.3f ShadowCalls=%u PrepareMs=%.3f PrepareCalls=%u SubmitMs=%.3f SubmitCalls=%u VertexUploadMs=%.3f VertexUploadCalls=%u\n",
        tick,world,players,fps,state.milliseconds[WingLink],state.calls[WingLink],
        state.milliseconds[OtherLink],state.calls[OtherLink],state.milliseconds[ClothSimulation],state.calls[ClothSimulation],
        state.milliseconds[ClothRender],state.calls[ClothRender],
        state.milliseconds[BoneAnimation],state.calls[BoneAnimation],state.milliseconds[VertexTransform],state.calls[VertexTransform],
        state.milliseconds[MeshRender],state.calls[MeshRender],state.milliseconds[ShadowRender],state.calls[ShadowRender],
        state.milliseconds[MeshPreparation],state.calls[MeshPreparation],state.milliseconds[MeshSubmission],state.calls[MeshSubmission],
        state.milliseconds[VertexUpload],state.calls[VertexUpload]);
    unsigned eligible = 0;
    unsigned largest = 0;
    for (const auto& group : state.opaqueMeshGroups) {
        eligible += group.second;
        if (group.second > largest)
            largest = group.second;
    }
    if (eligible > 0) {
        const unsigned groups = static_cast<unsigned>(state.opaqueMeshGroups.size());
        std::fprintf(file, "Time=%lu World=%d Players=%d OpaqueIndexedDraws=%u SameMeshTextureGroups=%u MaximumGroupsSaved=%u LargestGroup=%u\n",
            tick, world, players, eligible, groups, eligible - groups, largest);
    }
    if (state.calls[OpaqueGpu] > 0)
        std::fprintf(file, "Time=%lu World=%d Players=%d OpaqueGpuDraws=%u OpaqueGpuAttempts=%u OpaqueGpuMs=%.3f\n",
            tick, world, players, state.opaqueGpuDraws, state.calls[OpaqueGpu], state.milliseconds[OpaqueGpu]);
    std::fclose(file);
}
}
