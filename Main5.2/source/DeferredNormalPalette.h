#pragma once
#include <cstring>
#include <emmintrin.h>
namespace DeferredNormalPalette {
template<int Bones,int Meshes> class Cache {
    const void* owner=nullptr;
    unsigned generation=0;
    int boneCount=0,meshCount=0;
    float matrices[Bones][3][4];
    bool ready[Meshes]{};
    bool boneReady[Bones]{};
    __m128 columns[Bones][3];
public:
    bool Begin(const void* model,unsigned pose,const float (*input)[3][4],int bones,int meshes,bool enabled){
        owner=nullptr;
        if(!enabled||!model||!input||bones<=0||bones>Bones||meshes<0||meshes>Meshes)return false;
        std::memcpy(matrices,input,bones*sizeof(matrices[0]));
        std::memset(ready,0,sizeof(ready));
        std::memset(boneReady,0,bones*sizeof(boneReady[0]));
        owner=model;generation=pose;boneCount=bones;meshCount=meshes;
        return true;
    }
    bool Pending(const void* model,unsigned pose,int mesh)const{
        return owner==model&&generation==pose&&mesh>=0&&mesh<meshCount&&!ready[mesh];
    }
    template<class Normal> bool Compute(const void* model,unsigned pose,int mesh,
                                         const Normal* normals,int count,float (*out)[3],int capacity){
        if(!Pending(model,pose,mesh)||count<0||count>capacity||(count&&(!normals||!out)))return false;
        for(int i=0;i<count;++i)if(normals[i].Node<0||normals[i].Node>=boneCount)return false;
        for(int i=0;i<count;++i){
            const int node = normals[i].Node;
            auto& rotation = columns[node];
            if (!boneReady[node])
            {
                const auto& matrix = matrices[node];
                __m128 x = _mm_loadu_ps(matrix[0]);
                __m128 y = _mm_loadu_ps(matrix[1]);
                __m128 z = _mm_loadu_ps(matrix[2]);
                __m128 padding = _mm_setzero_ps();
                _MM_TRANSPOSE4_PS(x, y, z, padding);
                rotation[0] = x;
                rotation[1] = y;
                rotation[2] = z;
                boneReady[node] = true;
            }

            const float* p = normals[i].Normal;
            const __m128 xy = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(p[0]), rotation[0]),
                                         _mm_mul_ps(_mm_set1_ps(p[1]), rotation[1]));
            const __m128 result = _mm_add_ps(xy, _mm_mul_ps(_mm_set1_ps(p[2]), rotation[2]));
            _mm_storel_pi(reinterpret_cast<__m64*>(out[i]), result);
            _mm_store_ss(out[i] + 2, _mm_shuffle_ps(result, result, _MM_SHUFFLE(2, 2, 2, 2)));
        }
        ready[mesh]=true;return true;
    }
};
}
