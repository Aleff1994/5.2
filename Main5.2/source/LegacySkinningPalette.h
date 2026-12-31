#pragma once
namespace LegacySkinning {
inline void Rotate(const float* p,const float (*m)[4],float* out){
 out[0]=p[0]*m[0][0]+p[1]*m[0][1]+p[2]*m[0][2];
 out[1]=p[0]*m[1][0]+p[1]*m[1][1]+p[2]*m[1][2];
 out[2]=p[0]*m[2][0]+p[1]*m[2][1]+p[2]*m[2][2];
}
template<int Capacity> class Palette {
 const float (*bones)[3][4];
 int boneCount;
 float rotationScale,translationScale,origin[3];
 float prepared[Capacity][3][4];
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
    for(int row=0;row<3;++row){
     for(int col=0;col<3;++col)prepared[node][row][col]=bones[node][row][col]*rotationScale;
     prepared[node][row][3]=bones[node][row][3]*translationScale+origin[row];
    }
    ready[node]=true;
   }
   const float* p=vertices[i].Position;const auto& matrix=prepared[node];float* out=output[i];
   out[0]=p[0]*matrix[0][0]+p[1]*matrix[0][1]+p[2]*matrix[0][2]+matrix[0][3];
   out[1]=p[0]*matrix[1][0]+p[1]*matrix[1][1]+p[2]*matrix[1][2]+matrix[1][3];
   out[2]=p[0]*matrix[2][0]+p[1]*matrix[2][1]+p[2]*matrix[2][2]+matrix[2][3];
  }
  return true;
 }
};
}
