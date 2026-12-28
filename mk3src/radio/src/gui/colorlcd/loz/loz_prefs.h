// SPDX-License-Identifier: GPL-2.0-or-later
// Small redundant records. A failed write never truncates the active copy.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
namespace loz {
static constexpr uint32_t accents[]={
  0xff8a58,0x56e5cc,0x66c7ff,0xaca0ff,0xff93c6,0xff7867,0xffcf58,0xe7f0fa
};
static constexpr int accentCount=int(sizeof(accents)/sizeof(accents[0]));
inline uint32_t hashBytes(const void* src,unsigned size){
  const uint8_t* p=static_cast<const uint8_t*>(src);
  uint32_t h=2166136261u;
  for(unsigned i=0;i<size;i++)h=(h^p[i])*16777619u;
  return h;
}
struct Choices {
  uint8_t color=0,layout=0,pinA=0,privacy=0;
  uint8_t body=0,cells=0,stat=0,photo=0;
  uint16_t capacity=0,warning=350;
  uint8_t pinB=0,pinC=0,showNames=1,pinD=0;
  char favorite[48]{};
  uint8_t shortcut(int i)const{return i==0?pinA:i==1?pinB:i==2?pinC:pinD;}
  void setShortcut(int i,int v){if(i>=0&&i<4&&v>=0&&v<=144)(i==0?pinA:i==1?pinB:i==2?pinC:pinD)=uint8_t(v);}
  bool valid()const{
    for(int i=0;i<4;i++){
      auto id=shortcut(i);if(id>144)return false;
      if(id)for(int j=0;j<i;j++)if(shortcut(j)==id)return false;
    }
    return color<accentCount&&layout<2&&privacy<2&&body<4&&cells<=12&&
           stat<6&&photo<=1&&capacity<=30000&&warning>=270&&warning<=400&&
           showNames<2&&favorite[47]==0;
  }
};
struct Saved {
  uint32_t magic=0x325A354C;
  uint32_t serial=0;
  char subject[48]{};
  Choices c;
  uint32_t check=0;
  uint32_t signature()const{return hashBytes(this,sizeof(Saved)-4);}
  bool valid(const char* name)const{
    return magic==0x325A354C&&subject[47]==0&&strcmp(subject,name)==0&&
           check==signature()&&c.valid();
  }
};
static_assert(sizeof(Choices)==64&&sizeof(Saved)==124,"LOZ settings ABI changed");
template<class Files> class Records {
  Files& fs;
  uint32_t generation=0;
  char subject[48]{},stem[36]{};
  void name(char* path,int side)const{snprintf(path,48,"%s%d.dat",stem,side);}
public:
  Choices data;
  explicit Records(Files& f):fs(f){}
  void load(const char* model=nullptr){
    data=Choices();generation=0;
    snprintf(subject,sizeof(subject),"%.47s",model?model:"");
    if(model)snprintf(stem,sizeof(stem),"/LOZDATA/M%08lx-",static_cast<unsigned long>(hashBytes(subject,strlen(subject))));
    else snprintf(stem,sizeof(stem),"/LOZDATA/UI-");
    Saved r;char path[48];bool ok=false;
    for(int i=0;i<2;i++){
      name(path,i);
      if(fs.read(path,&r,sizeof(r))&&r.valid(subject)&&(!ok||int32_t(r.serial-generation)>0)){
        generation=r.serial;data=r.c;ok=true;
      }
    }
  }
  bool save(const Choices& c){
    if(!c.valid()||!*stem)return false;
    Saved r;snprintf(r.subject,sizeof(r.subject),"%s",subject);r.serial=generation+1;
    r.c=c;r.check=r.signature();char path[48];name(path,r.serial&1u);
    if(!fs.write(path,&r,sizeof(r)))return false;
    Saved copy;
    if(!fs.read(path,&copy,sizeof(copy))||memcmp(&copy,&r,sizeof(r)))return false;
    generation=r.serial;data=c;return true;
  }
};
}
