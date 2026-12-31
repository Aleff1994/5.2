#pragma once
#include <cstddef>
namespace MonsterDetailBudget {
// Retain the reduced material mode until the crowd disperses, avoiding
// oscillation when a saved frame reaches the 60 FPS cap.
inline bool Update(bool previous,bool enabled,int visible,float fps) {
    if(!enabled || visible<8)return false;
    return previous || (visible>=12 && fps>0.f && fps<55.f);
}
template<std::size_t Capacity> class Nearest {
    const void* objects[Capacity]{};
    float distances[Capacity]{};
    std::size_t count=0;
public:
    void Clear(){count=0;}
    void Add(const void* object,float distanceSquared){
        if(!object || distanceSquared<0.f)return;
        for(std::size_t i=0;i<count;++i)if(objects[i]==object)return;
        if(count<Capacity){objects[count]=object;distances[count++]=distanceSquared;return;}
        std::size_t farthest=0;
        for(std::size_t i=1;i<count;++i)if(distances[i]>distances[farthest])farthest=i;
        if(distanceSquared<distances[farthest]){objects[farthest]=object;distances[farthest]=distanceSquared;}
    }
    bool Contains(const void* object)const {
        for(std::size_t i=0;i<count;++i)if(objects[i]==object)return true;
        return false;
    }
};
}
