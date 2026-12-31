#pragma once
#include "../../Utilities/WaterInteraction.h"
#include "../../Utilities/WaterProtocol.h"
#include <map>
#include "MapManager.h"
#include "ZzzCharacter.h"
#include "ZzzAI.h"
#include "ZzzLodTerrain.h"
namespace WaterWorld {
struct Contact { float x=0,y=0;DWORD step=0,updated=0;float immersion=0,headOffset=0;int key=0;bool wet=false; };
struct Ripple {float x=0,y=0,z=0,power=0;DWORD born=0;bool active=false;};
struct State {WaterInteraction::Grid grid,noria;bool loaded=false,enabled=false;int world=-1;Contact contacts[MAX_CHARACTERS_CLIENT];Ripple rings[32];unsigned slot=0;std::map<unsigned,bool> diving;DWORD lastSkillImpact=0;};
inline State& Get(){static State s;return s;}
inline bool Ready(){State& s=Get();if(!s.loaded){s.loaded=true;s.enabled=GetPrivateProfileIntA("WaterInteraction","Enabled",1,".\\config.ini")!=0 && s.grid.Load("Data\\Custom\\Water0.bin",0);s.noria.Load("Data\\Custom\\Water3.bin",3);}return s.enabled;}
inline bool Supported(int world){return world==0||world==3;}
inline const WaterInteraction::Grid& DepthGrid(int world){return world==3?Get().noria:Get().grid;}
inline void MapChanged(){State& s=Get();int world=SceneFlag==MAIN_SCENE?gMapManager->currentMap:-1;if(s.world!=world){s.world=world;s.diving.clear();for(auto& c:s.contacts)c=Contact();for(auto& r:s.rings)r=Ripple();s.slot=0;}}
inline float Depth(float x,float y){return Ready()&&SceneFlag==MAIN_SCENE&&Supported(gMapManager->currentMap)?DepthGrid(gMapManager->currentMap).Sample(x/TERRAIN_SCALE,y/TERRAIN_SCALE):0.f;}
inline void Unblock(int world,WORD* wall){if(!Supported(world)||!Ready())return;const auto& grid=DepthGrid(world);if(grid.depth.size()!=65536)return;for(int i=0;i<65536;++i)if(grid.depth[i] && (wall[i]&~TW_CHARACTER)==TW_NOMOVE)wall[i]&=~TW_NOMOVE;}
inline void Emit(float x,float y,float z,float power){State& s=Get();Ripple& r=s.rings[s.slot++%32];r.x=x;r.y=y;r.z=z;r.power=power;r.born=GetTickCount();r.active=true;}
// Surface wakes follow existing fish motion; no extra fish or splash particles.
inline void FishMoved(int index, bool active, float x, float y, float z){
 struct Track {float x=0,y=0;DWORD stamp=0;bool valid=false;};
 static Track tracks[MAX_FISHS];static int world=-1;static DWORD globalStamp=0;
 MapChanged();
 if(world!=Get().world){world=Get().world;for(auto& t:tracks)t=Track();globalStamp=0;}
 if(index<0||index>=MAX_FISHS)return;
 Track& t=tracks[index];
 if(!active||!Ready()||SceneFlag!=MAIN_SCENE||!Supported(gMapManager->currentMap)){t.valid=false;return;}
 int tile=TERRAIN_INDEX_REPEAT((int)(x/TERRAIN_SCALE),(int)(y/TERRAIN_SCALE));
 float surface=RequestTerrainHeight(x,y);
 if((TerrainMappingLayer1[tile]!=5&&TerrainMappingLayer2[tile]!=5)||fabsf(z-surface)>30.f){t.valid=false;return;}
 DWORD now=GetTickCount();float dx=x-t.x,dy=y-t.y,distance=dx*dx+dy*dy;
 if(!t.valid||distance>160.f*160.f){t.x=x;t.y=y;t.stamp=now;t.valid=true;return;}
 if(now-t.stamp>=400&&now-globalStamp>=180&&distance>=12.f*12.f){
  Emit(x,y,surface+3.f,.12f);t.x=x;t.y=y;t.stamp=now;globalStamp=now;
 }
}
inline void Receive(const unsigned char* packet,unsigned size){
 if(!WaterProtocol::Valid(packet,size)||!Ready())return;MapChanged();if(!Supported(gMapManager->currentMap)||packet[8]!=gMapManager->currentMap)return;
 if(packet[5]==0){if(Get().diving.size()>MAX_CHARACTERS_CLIENT*8)Get().diving.clear();Get().diving[WaterProtocol::Actor(packet)]=packet[9]==1;}
 else {float x=(packet[11]+.5f)*TERRAIN_SCALE,y=(packet[12]+.5f)*TERRAIN_SCALE;if(Depth(x,y)>2.f)Emit(x,y,RequestTerrainHeight(x,y)+5.f,packet[13]*.01f);}
}
inline void SkillImpact(float x,float y,float z){
 if(Depth(x,y)<=2.f||fabsf(z-RequestTerrainHeight(x,y))>120.f)return;
 DWORD now=GetTickCount();if(now-Get().lastSkillImpact<160)return;Get().lastSkillImpact=now;Emit(x,y,RequestTerrainHeight(x,y)+5.f,.55f);
}
inline bool Swimming(CHARACTER* c){return c&&c->Dead==0&&c->Object.Type==MODEL_PLAYER&&Depth(c->Object.Position[0],c->Object.Position[1])>=135.f;}
inline void ShoreRamp(float* height){
 if(!Ready()||gMapManager->currentMap!=0||Get().grid.At(168,112)!=1)return;
 for(int y=111;y<=114;++y){float water=height[y*256+166],bank=height[y*256+170];for(int x=167;x<170;++x)height[y*256+x]=water+(bank-water)*(x-166)*.25f;}
}
inline void Move(CHARACTER* c){
 MapChanged();
 if(!Ready()||SceneFlag!=MAIN_SCENE||!Supported(gMapManager->currentMap))return;
 if(c->GetKind()!=KIND_PLAYER&&c->GetKind()!=KIND_MONSTER)return;
 int index=gmCharacters->GetCharacterIndex(c);if(index<0||index>=MAX_CHARACTERS_CLIENT)return;
 OBJECT& o=c->Object;Contact& last=Get().contacts[index];if(last.key!=c->Key){last=Contact();last.key=c->Key;}
 float depth=Depth(o.Position[0],o.Position[1]);bool wet=depth>2.f;DWORD now=GetTickCount();
 if(wet){
  float surface=RequestTerrainHeight(o.Position[0],o.Position[1]);
  // Movement remains server-authoritative in XY; the same depth grid defines the visual bed.
  bool isPlayer=o.Type==MODEL_PLAYER;
  bool diving=isPlayer&&Get().diving[(unsigned)c->Key&0x7FFFu];
  if(depth<100.f&&isPlayer)Get().diving[(unsigned)c->Key&0x7FFFu]=false;
  float swimBlend=isPlayer&&!diving?(std::min)(1.f,(std::max)(0.f,(depth-110.f)/50.f)):0.f;
  float immersion=WaterInteraction::BodyDepth(depth,isPlayer,diving);
  // Bone transforms are model-relative. Align the actual animated head with the
  // surface instead of treating the model origin as the swimmer's body.
  if(isPlayer && !diving && depth>=135.f &&
     (o.CurrentAction==PLAYER_WALK_SWIM || o.CurrentAction==PLAYER_RUN_SWIM)){
   BMD* model=gmClientModels->GetModel(o.Type);
   vec4_t* head=model?o.GetBoneTransform(model->BoneHead):NULL;
   if(head){float offset=head[2][3]*o.Scale;
    if(offset==offset && offset>15.f && offset<300.f)last.headOffset=offset;}
   if(last.headOffset>15.f){
    float aligned=(std::max)(0.f,last.headOffset-8.f);
    immersion=depth*(1.f-swimBlend)+aligned*swimBlend;
   }
  }
  float dt=last.updated?(now-last.updated)*.001f:1.f;if(dt>.1f)dt=.1f;
  if(!last.wet)last.immersion=0;
  last.immersion+=(immersion-last.immersion)*(1.f-expf(-dt/0.12f));last.updated=now;
  o.Position[2]=surface-last.immersion;
  if(c->Dead==0&&o.Type==MODEL_PLAYER){
   bool female=c->GetBaseClass()==CLASS_ELF;
   bool locomotion=o.CurrentAction<=PLAYER_FLY_CROSSBOW ||
    (o.CurrentAction>=PLAYER_FENRIR_RUN&&o.CurrentAction<=PLAYER_FENRIR_WALK_WEAPON_LEFT)||
    o.CurrentAction==PLAYER_RUN_RIDE_HORSE||o.CurrentAction==PLAYER_STOP_RIDE_HORSE||
    o.CurrentAction==PLAYER_STOP_FLY_BOW||o.CurrentAction==PLAYER_FLY_RIDE||o.CurrentAction==PLAYER_FLY_RIDE_WEAPON;
   if(depth>=135.f&&locomotion){SetAction(&o,c->Movement&&c->Run>=40?PLAYER_RUN_SWIM:PLAYER_WALK_SWIM);}
   else
   if(o.CurrentAction==PLAYER_FLY||o.CurrentAction==PLAYER_FLY_CROSSBOW)
    SetAction(&o,female?PLAYER_WALK_FEMALE:PLAYER_WALK_MALE);
   else if(o.CurrentAction==PLAYER_STOP_FLY||o.CurrentAction==PLAYER_STOP_FLY_BOW||o.CurrentAction==PLAYER_STOP_FLY_CROSSBOW)
    SetAction(&o,female?PLAYER_STOP_FEMALE:PLAYER_STOP_MALE);
  }
  float dx=o.Position[0]-last.x,dy=o.Position[1]-last.y;
  if(c->Dead==0&&(!last.wet||(now-last.step>=170&&(dx*dx+dy*dy>=22.f*22.f||(isPlayer&&depth>=135.f&&now-last.step>=650))))){
   Emit(o.Position[0],o.Position[1],surface+5.f,last.wet?(depth<100.f?0.34f:0.18f):0.45f);
   last.x=o.Position[0];last.y=o.Position[1];last.step=now;
  }
 }else if(last.wet&&c->Dead==0){o.Position[2]=RequestTerrainHeight(o.Position[0],o.Position[1]);if(o.Type==MODEL_PLAYER&&(o.CurrentAction==PLAYER_WALK_SWIM||o.CurrentAction==PLAYER_RUN_SWIM))SetAction(&o,c->GetBaseClass()==CLASS_ELF?PLAYER_STOP_FEMALE:PLAYER_STOP_MALE);Emit(last.x,last.y,RequestTerrainHeight(last.x,last.y)+5.f,0.22f);}
 last.wet=wet;
}
inline int ShaderRipples(float data[8][4]){
 if(!Ready()||!Supported(gMapManager->currentMap))return 0;DWORD now=GetTickCount();int count=0;
 for(unsigned ageIndex=0;ageIndex<32&&count<8;++ageIndex){const Ripple& r=Get().rings[(Get().slot-1-ageIndex)%32];float age=(now-r.born)*.001f;if(!r.active||age>1.8f)continue;data[count][0]=r.x;data[count][1]=r.y;data[count][2]=age;data[count][3]=r.power;++count;}return count;
}
class SurfaceDepthScope {
 GLboolean previous;bool changed;
public:
 explicit SurfaceDepthScope(bool enabled):previous(GL_TRUE),changed(enabled){if(changed){glGetBooleanv(GL_DEPTH_WRITEMASK,&previous);glDepthMask(GL_FALSE);}}
 ~SurfaceDepthScope(){if(changed)glDepthMask(previous);}
};
inline void Render(){
 if(!Ready()||SceneFlag!=MAIN_SCENE||!Supported(gMapManager->currentMap))return;
 glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_COLOR_BUFFER_BIT|GL_LINE_BIT|GL_DEPTH_BUFFER_BIT);
 glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);glLineWidth(1.f);
 DWORD now=GetTickCount();
 for(const Ripple& r:Get().rings){float age=(now-r.born)*.001f;if(!r.active||age>1.8f)continue;
  float radius=10.f+age*72.f,fade=1.f-age/1.8f;
  for(int ring=0;ring<2;++ring){float rad=radius-ring*6.f;if(rad<1.f)continue;glColor4f(.55f,.77f,.80f,fade*(ring?.13f:.25f));glBegin(GL_LINE_LOOP);
   for(int j=0;j<40;++j){float a=j*6.2831853f/40.f;glVertex3f(r.x+cosf(a)*rad,r.y+sinf(a)*rad,r.z+1.4f*sinf(a*3.f+age*7.f));}glEnd();}
  if(age<.55f&&r.power>.3f){glColor4f(.65f,.84f,.87f,(1.f-age/.55f)*.65f);glBegin(GL_LINES);for(int j=0;j<10;++j){float a=j*6.2831853f/10.f;float rad=age*85.f+4.f;float h=(std::max)(0.f,100.f*age-180.f*age*age);glVertex3f(r.x+cosf(a)*rad,r.y+sinf(a)*rad,r.z+h);glVertex3f(r.x+cosf(a)*(rad+2.f),r.y+sinf(a)*(rad+2.f),r.z+h+4.f);}glEnd();}
 }
 glPopAttrib();
}
}
