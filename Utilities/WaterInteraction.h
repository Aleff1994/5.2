#pragma once
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <vector>
namespace WaterInteraction {
struct Grid {
 std::vector<unsigned char> depth;
 bool Load(const char* path, unsigned expectedMap) {
  depth.clear(); FILE* f=std::fopen(path,"rb"); if(!f)return false;
  unsigned char magic[4]; std::uint32_t map=0,count=0,hash=0;
  bool ok=std::fread(magic,1,4,f)==4 && magic[0]=='W' && magic[1]=='T' && magic[2]=='R' && magic[3]=='1' &&
   std::fread(&map,4,1,f)==1 && std::fread(&count,4,1,f)==1 && std::fread(&hash,4,1,f)==1 && map==expectedMap && count==65536;
  if(ok){depth.resize(count);ok=std::fread(depth.data(),1,count,f)==count && std::fgetc(f)==EOF;}
  std::fclose(f);std::uint32_t check=2166136261u;
  if(ok){for(unsigned char v:depth)check=(check^v)*16777619u;ok=check==hash;}
  if(!ok)depth.clear();return ok;
 }
 unsigned char At(int x,int y) const {return depth.size()==65536 && x>=0&&x<256&&y>=0&&y<256?depth[y*256+x]:0;}
 float Sample(float x,float y) const {
  if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=256||y>=256)return 0;
  x-=0.5f;y-=0.5f;int ix=(int)std::floor(x),iy=(int)std::floor(y);float fx=x-ix,fy=y-iy;
  return (At(ix,iy)*(1-fx)+At(ix+1,iy)*fx)*(1-fy)+(At(ix,iy+1)*(1-fx)+At(ix+1,iy+1)*fx)*fy;
 }
};
inline bool CanSwim(unsigned depth){return depth>=135;}
inline bool ShouldDrown(unsigned depth,bool player,bool diving){return depth>=160&&(!player||diving);}
inline float BodyDepth(float depth,bool player,bool diving){
 if(!std::isfinite(depth)||depth<=0)return 0;
 float blend=player&&!diving?(std::min)(1.f,(std::max)(0.f,(depth-110.f)/50.f)):0.f;
 return depth*(1.f-blend)+42.f*blend;
}
struct Breath {
 std::uint32_t submerged=0,lastDamage=0;bool active=false;
 void Reset(){active=false;submerged=lastDamage=0;}
 bool Tick(std::uint32_t now,bool under,unsigned graceMs,unsigned intervalMs) {
  if(!under){Reset();return false;}
  if(!active){active=true;submerged=lastDamage=now;return false;}
  if(std::uint32_t(now-submerged)<graceMs||std::uint32_t(now-lastDamage)<intervalMs)return false;
  lastDamage=now;return true; // Never catch up missed seconds in one burst.
 }
};
inline int Damage(double maximum,double life,unsigned percent) {
 if(!std::isfinite(maximum)||!std::isfinite(life)||maximum<=0||life<=0||percent==0)return 0;
 double amount=(std::max)(1.0,std::floor(maximum*(std::min)(percent,100u)/100.0));
 return (int)(std::min)(2147483647.0,(std::min)(std::ceil(life),amount));
}
}
