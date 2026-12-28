// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only adapter for the upstream, unmodified telemetry/msp_shared.c.
// No flight-controller code is linked into the radio or the normal simulator.
#pragma once
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define USE_MSP_OVER_TELEMETRY
#define STATIC_UNIT_TESTED static
#define ARRAYEND(ar) ((ar)+sizeof(ar)/sizeof((ar)[0]))
#define ARRAYLEN(ar) (sizeof(ar)/sizeof((ar)[0]))
#define MSP_EEPROM_WRITE 250
#define MSP_RESULT_ERROR (-1)
#ifndef MSP_TLM_INBUF_SIZE
#define MSP_TLM_INBUF_SIZE 192
#endif
#ifndef MSP_TLM_OUTBUF_SIZE
#define MSP_TLM_OUTBUF_SIZE 320
#endif
typedef struct { uint8_t *ptr; uint8_t *end; } sbuf_t;
static inline sbuf_t* sbufInit(sbuf_t* p,uint8_t* a,uint8_t* b){p->ptr=a;p->end=b;return p;}
static inline int sbufBytesRemaining(const sbuf_t* p){return (int)(p->end-p->ptr);}
static inline void sbufAdvance(sbuf_t* p,int count){assert(count>=0&&sbufBytesRemaining(p)>=count);p->ptr+=count;}
static inline void sbufSwitchToReader(sbuf_t* p,uint8_t* base){p->end=p->ptr;p->ptr=base;}
static inline void sbufWriteData(sbuf_t* p,const void* from,int size){
  assert(size>=0&&sbufBytesRemaining(p)>=size);if(size)memcpy(p->ptr,from,(size_t)size);sbufAdvance(p,size);
}
static inline void sbufWriteU8(sbuf_t* p,uint8_t b){sbufWriteData(p,&b,1);}
static inline void sbufWriteU16(sbuf_t* p,uint16_t b){sbufWriteU8(p,b);sbufWriteU8(p,b>>8);}
typedef void (*mspResponseFnPtr)(uint8_t*,uint8_t);
typedef void (*mspPostProcessFnPtr)(void*);
typedef struct {sbuf_t buf;int16_t cmd;uint8_t flags;int16_t result;} mspPacket_t;
typedef int mspDescriptor_t;
static inline int mspDescriptorAlloc(void){return 1;}
extern int controllerAnswer(int,const uint8_t*,int,uint8_t*,int);
static inline int mspFcProcessCommand(mspDescriptor_t fd,mspPacket_t* in,mspPacket_t* out,mspPostProcessFnPtr* post){
  (void)fd;(void)post;
  out->cmd=in->cmd;
  int n=controllerAnswer(in->cmd,in->buf.ptr,sbufBytesRemaining(&in->buf),out->buf.ptr,sbufBytesRemaining(&out->buf));
  if(n<0){out->result=MSP_RESULT_ERROR;return MSP_RESULT_ERROR;}
  sbufAdvance(&out->buf,n);out->result=1;return 1;
}
