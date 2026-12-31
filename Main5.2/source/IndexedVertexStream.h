#pragma once
namespace IndexedVertexStream {
// Pack directly from the transformed mesh; preserve UV/normal seam mapping.
inline void Pack(float* destination,int count,const int* vertexMap,const int* normalMap,
                 const float (*positions)[3],const float (*light)[3],
                 const float (*uv)[2],bool lit,float alpha){
    const int stride=lit?9:5;
    for(int n=0;n<count;++n){
        float* out=destination+n*stride;
        const float* p=positions[vertexMap[n]];
        out[0]=p[0];out[1]=p[1];out[2]=p[2];
        out[3]=uv[n][0];out[4]=uv[n][1];
        if(lit){const float* color=light[normalMap[n]];
            out[5]=color[0];out[6]=color[1];out[7]=color[2];out[8]=alpha;}
    }
}
}
