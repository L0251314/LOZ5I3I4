// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <string.h>
namespace loz {
// One dedicated producer (UI) and one consumer (internal CRSF pulse builder).
// Slots already used by EdgeTX for binding, model ID, pings or Lua never
// reach selectFrame(). Existing channel data stays in place unless a single
// eligible ground request is present. The RF path has no locks or allocations.
class StationTx {
  alignas(4) uint32_t published=0,finished=0,cancelled=0,dropped=0;
  uint32_t offeredAt=0,previous=0;
  uint8_t data[14]{},size=0,credits=0;
  bool sent=false;
  // The actual CRSF frame, including output limits, trims and switch mode, is
  // the authority for the transmitter's arm intent. It cannot prove FC state.
  // Only the pulse task writes these three non-atomic values.
  uint32_t safeSince=0,lastFrame=0;
  bool settling=false;
  alignas(4) uint32_t grant=0;
  static uint32_t load(const uint32_t& n){return __atomic_load_n(&n,__ATOMIC_ACQUIRE);}
  static void store(uint32_t& n,uint32_t v){__atomic_store_n(&n,v,__ATOMIC_RELEASE);}
  uint8_t channel(){if(credits<4)credits++;return 0;}
public:
  static constexpr uint32_t minTicks=6,maxAge=15,settle=25,maxGap=10;
  // EdgeTX 2.12.6 packs 16 x 11-bit channels and an extra arming status byte.
  // Accept only a clear low CH5 (<800 CRSF counts) or a configured, low switch.
  // A centered or unconfigured arm source must not allow ground-station traffic.
  static bool frameSafe(const uint8_t* p,unsigned len,bool configured){
    if(!configured||!p||len!=27||p[0]!=0xee||p[1]!=25||p[2]!=0x16)return false;
    if(p[25]==0)return true;
    if(p[25]!=2)return false;
    const unsigned ch5=(p[8]>>4)|((p[9]&127u)<<4);
    return ch5>=1 && ch5<800;
  }
  bool allowed(uint32_t now)const{
    const uint32_t status=load(grant);
    return (status&0x80000000u)&&((now-status)&0x7fffffffu)<=maxGap;
  }
  // Called once on each normal internal channel slot. The already-encoded
  // channel packet remains untouched unless this exact slot is safe to use.
  unsigned selectFrame(uint8_t* p,unsigned len,uint32_t now,bool configured){
    const bool safe=frameSafe(p,len,configured);
    if(!settling||now-lastFrame>maxGap||!safe){
      safeSince=now;settling=safe;credits=0;
    }
    lastFrame=now;
    const bool ready=safe&&now-safeSince>=settle;
    store(grant,ready?(now|0x80000000u):0);
    auto n=channelOrRequest(p,now,ready);
    return n?n:len;
  }
  // Producer: a ticket is a positive sequence, or zero when the slot is full.
  uint32_t offer(const uint8_t* p,uint8_t n,uint32_t now){
    auto seq=load(published);
    if(!allowed(now)||!p||n<8||n>sizeof(data)||p[0]!=0xee||p[1]+2!=n||(p[2]!=0x7a&&p[2]!=0x7c)||
       p[3]!=0xc8||p[4]!=0xea||load(finished)!=seq)return 0;
    uint32_t ticket=seq==UINT32_MAX?1:seq+1;
    memcpy(data,p,n);size=n;offeredAt=now;
    store(cancelled,0);store(dropped,0);store(published,ticket);return ticket;
  }
  // Only queried for the most recently accepted ticket. Negative means that
  // this fragment expired. Higher layers abort the transaction without retry.
  int state(uint32_t ticket)const{
    if(!ticket)return 0;
    if(load(finished)!=ticket)return 1;
    return load(dropped)==ticket?-1:0;
  }
  void cancel(uint32_t ticket){if(ticket)store(cancelled,ticket);}
  // Consumer only. Return at least four channel updates between our fragments,
  // and allow at most one fragment per 60 ms even at high module packet rates.
private:
  uint8_t channelOrRequest(uint8_t* dst,uint32_t now,bool ready){
    auto seq=load(published);
    if(seq==load(finished))return channel();
    if(!ready||load(cancelled)==seq||now-offeredAt>maxAge){
      store(dropped,seq);store(finished,seq);return channel();
    }
    if(credits<4||(sent&&now-previous<minTicks))return channel();
    uint8_t n=size;
    memcpy(dst,data,n);
    credits=0;sent=true;previous=now;
    store(finished,seq);return n;
  }
};
extern StationTx stationTx;
} // namespace loz
