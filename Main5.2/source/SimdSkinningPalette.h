#pragma once
#include <xmmintrin.h>
namespace LegacySkinningSIMD {
inline void Rotate(const float* p,const float (*m)[4],float* out){
 out[0]=p[0]*m[0][0]+p[1]*m[0][1]+p[2]*m[0][2];
 out[1]=p[0]*m[1][0]+p[1]*m[1][1]+p[2]*m[1][2];
 out[2]=p[0]*m[2][0]+p[1]*m[2][1]+p[2]*m[2][2];
}
template<int Capacity> class Palette {
 const float (*bones)[3][4];
 int boneCount;
 float rotationScale,translationScale,origin[3];
 __m128 prepared[Capacity][4];
 bool ready[Capacity]{};
public:
 Palette(const float (*matrices)[3][4],int count,float boneScale,float bodyScale,
         float inputScale,bool translate,const float* bodyOrigin):bones(matrices),boneCount(count){
  translationScale=translate?bodyScale:1.f;
  // Legacy Monk scaling applies only when BoneScale is exactly one.
  const float positionScale=boneScale==1.f && inputScale!=0.f?inputScale:1.f;
  rotationScale=boneScale*positionScale*translationScale;
  for(int axis=0;axis<3;++axis)origin[axis]=translate?bodyOrigin[axis]:0.f;
 }
 bool Valid()const{return bones && boneCount>0 && boneCount<=Capacity;}
 template<class Vertex> bool Transform(const Vertex* vertices,int count,float (*output)[3],int outputCapacity){
  if(!Valid() || count<0 || count>outputCapacity || (count && (!vertices || !output)))return false;
  for(int i=0;i<count;++i){
   const int node=vertices[i].Node;
   if(node<0 || node>=boneCount)return false;
   if(!ready[node]){
    for(int col=0;col<3;++col){
     prepared[node][col]=_mm_mul_ps(_mm_set_ps(0.f,bones[node][2][col],bones[node][1][col],bones[node][0][col]),_mm_set1_ps(rotationScale));
    }
    prepared[node][3]=_mm_add_ps(_mm_mul_ps(_mm_set_ps(0.f,bones[node][2][3],bones[node][1][3],bones[node][0][3]),_mm_set1_ps(translationScale)),_mm_set_ps(0.f,origin[2],origin[1],origin[0]));
    ready[node]=true;
   }
   const float* p=vertices[i].Position;const auto& matrix=prepared[node];float* out=output[i];
   __m128 result=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(p[0]),matrix[0]),_mm_mul_ps(_mm_set1_ps(p[1]),matrix[1]));
   result=_mm_add_ps(result,_mm_mul_ps(_mm_set1_ps(p[2]),matrix[2]));
   result=_mm_add_ps(result,matrix[3]);
   _mm_store_ss(out,result);
   _mm_store_ss(out+1,_mm_shuffle_ps(result,result,_MM_SHUFFLE(1,1,1,1)));
   _mm_store_ss(out+2,_mm_shuffle_ps(result,result,_MM_SHUFFLE(2,2,2,2)));
  }
  return true;
 }
};
}
