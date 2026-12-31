#pragma once
namespace WaterBridge {
struct Edge {float x,y,c,s;};
static const Edge edges[]={
{9998.10546875f,12554.62304688f,0.00000000f,-1.00000000f},
{10795.88281250f,12554.68066406f,0.00000000f,-1.00000000f},
{10002.45703125f,13046.36230469f,0.00000000f,1.00000000f},
{10800.30859375f,13046.58398438f,0.00000000f,1.00000000f},
{13154.82910156f,9401.66503906f,-1.00000000f,0.00000000f},
{13646.41113281f,9398.59863281f,1.00000000f,0.00000000f},
{13154.17773438f,10201.29785156f,-1.00000000f,0.00000000f},
{13645.52734375f,10196.11621094f,1.00000000f,0.00000000f},
{13154.78027344f,15498.90917969f,-1.00000000f,0.00000000f},
{13651.47558594f,15502.44726562f,1.00000000f,0.00000000f},
{13154.96191406f,16300.08398438f,-1.00000000f,0.00000000f},
{13651.10351562f,16300.64257812f,1.00000000f,0.00000000f},
{15996.33007812f,12551.29785156f,0.00000000f,-1.00000000f},
{15998.41894531f,13047.44238281f,0.00000000f,1.00000000f},
{16795.05273438f,12551.23925781f,0.00000000f,-1.00000000f},
{16801.12500000f,13049.43261719f,0.00000000f,1.00000000f},
};
// Ground below the deck must not become a two-sided ceiling through the arches.
// This changes rasterization only; terrain heights, bridge meshes and pathing stay intact.
inline bool IsDeckFace(const float (*v)[3]){
 float lo=v[0][2],hi=lo,x=0,y=0;
 for(int i=0;i<4;++i){lo=fminf(lo,v[i][2]);hi=fmaxf(hi,v[i][2]);x+=v[i][0]*.25f;y+=v[i][1]*.25f;}
 if(hi-lo>2.f||lo<140.f||hi>200.f)return false;
 for(const Edge& e:edges){float dx=x-e.x,dy=y-e.y;float normal=dx*e.c+dy*e.s,tangent=-dx*e.s+dy*e.c;
  if(normal>=-520.f&&normal<=100.f&&fabsf(tangent)<=430.f)return true;
 }
 return false;
}
class DeckCullScope {
 bool active;
public:
 explicit DeckCullScope(bool enabled):active(enabled){if(active){glPushAttrib(GL_ENABLE_BIT|GL_POLYGON_BIT);glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CCW);}}
 ~DeckCullScope(){if(active)glPopAttrib();}
};
// The original bridge deck stays intact. Only steep water faces beneath its rails are flattened.
class FaceScope {
 float (*vertices)[3];float saved[4];bool active;
public:
 FaceScope(bool enabled,float (*v)[3]):vertices(v),active(false){
  if(!enabled)return;float lo=v[0][2],hi=lo,x=0,y=0;
  for(int i=0;i<4;++i){if(v[i][2]<lo)lo=v[i][2];if(v[i][2]>hi)hi=v[i][2];x+=v[i][0]*.25f;y+=v[i][1]*.25f;}
  if(hi-lo<70.f)return;
  for(const Edge& e:edges){float dx=x-e.x,dy=y-e.y;float normal=dx*e.c+dy*e.s,tangent=-dx*e.s+dy*e.c;
   if(fabsf(normal)>180.f||fabsf(tangent)>500.f)continue;
   active=true;for(int i=0;i<4;++i){saved[i]=v[i][2];v[i][2]=lo;}break;
  }
 }
 ~FaceScope(){if(active)for(int i=0;i<4;++i)vertices[i][2]=saved[i];}
};
}
