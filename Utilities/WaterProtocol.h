#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace WaterProtocol {
static const unsigned Size=16;
inline void Build(unsigned char (&p)[Size],unsigned kind,unsigned actor,unsigned map,unsigned mode,unsigned breath,unsigned x=0,unsigned y=0,unsigned power=0,unsigned skill=0){
 std::memset(p,0,Size);p[0]=0xC1;p[1]=Size;p[2]=0xF3;p[3]=0x6D;p[4]=1;p[5]=(unsigned char)kind;p[6]=(unsigned char)(actor>>8);p[7]=(unsigned char)actor;p[8]=(unsigned char)map;p[9]=(unsigned char)mode;p[10]=(unsigned char)breath;p[11]=(unsigned char)x;p[12]=(unsigned char)y;p[13]=(unsigned char)power;p[14]=(unsigned char)(skill>>8);p[15]=(unsigned char)skill;
}
inline bool Valid(const unsigned char* p,std::size_t size){return p&&size==Size&&p[0]==0xC1&&p[1]==Size&&p[2]==0xF3&&p[3]==0x6D&&p[4]==1&&p[5]<=1&&(p[8]==0||p[8]==3)&&p[9]<=2&&p[10]<=60&&p[13]<=100;}
inline unsigned Actor(const unsigned char* p){return (unsigned(p[6])<<8)|p[7];}
}
