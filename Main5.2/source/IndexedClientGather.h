#pragma once
namespace IndexedClientGather {
// Topology maps are immutable. Read them directly instead of resolving each
// triangle corner again on every draw. Unlit passes never read normal/light data.
inline void Gather(float (*out)[3],float (*colors)[4],int count,
                   const int* vertices,const int* normals,
                   const float (*positions)[3],const float (*light)[3],
                   bool lit,float alpha,bool copyPositions = true) {
    if (copyPositions) {
        for(int n=0;n<count;++n){
            const float* p=positions[vertices[n]];
            out[n][0]=p[0];out[n][1]=p[1];out[n][2]=p[2];
        }
    }
    if(lit)for(int n=0;n<count;++n){
        const float* c=light[normals[n]];
        colors[n][0]=c[0];colors[n][1]=c[1];colors[n][2]=c[2];colors[n][3]=alpha;
    }
}
}
