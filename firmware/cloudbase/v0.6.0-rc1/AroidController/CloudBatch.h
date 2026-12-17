#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include "Calibration.h"

// Epoch is UTC seconds. Server expects milliseconds, max 30 samples, one 5-min bucket.
struct CloudSample {
  uint32_t epoch;
  float ti, hi, to, ho, lux, vpd, dew, ppfd, dli, factor;
  uint32_t coverage;
  int16_t light, fan, ptc, humidifier; // commanded output, -1 unknown; not physical feedback
};
constexpr unsigned CLOUD_QUEUE_CAP=300, CLOUD_BATCH_CAP=20;
inline uint32_t cloudBucket(uint32_t epoch){return epoch/300U;}
inline bool cloudCanAppend(const CloudSample *batch,size_t n,const CloudSample &s){
  return n<CLOUD_BATCH_CAP && s.epoch && (!n || (s.epoch>batch[n-1].epoch && cloudBucket(s.epoch)==cloudBucket(batch[0].epoch)));
}
inline bool cloudJsonNum(float f,char *out,size_t cap){
  int n=isfinite(f)?snprintf(out,cap,"%.4f",(double)f):snprintf(out,cap,"null");
  return n>0 && (size_t)n<cap;
}
inline bool cloudSampleJSON(const CloudSample &s,char *out,size_t cap){
  // Keep original V0.5.3 readings intact; corrected CH1 is explicitly versioned.
  // The new main CH1 values use the existing frozen model, with raw values nested.
  const Cal040 c=correct040(s.to,s.ho);
  const float vals[]={s.ti,s.hi,c.t,c.h,s.lux,s.vpd,s.dew,s.ppfd,s.dli,s.factor,s.to,s.ho,c.rawVpd,c.vpd};
  char b[14][24];for(unsigned i=0;i<14;i++)if(!cloudJsonNum(vals[i],b[i],sizeof b[i]))return false;
  char act[4][8];const int16_t outputs[]={s.light,s.fan,s.ptc,s.humidifier};
  for(unsigned i=0;i<4;i++){if(outputs[i]>=0&&outputs[i]<=100)snprintf(act[i],sizeof act[i],"%d",(int)outputs[i]);else snprintf(act[i],sizeof act[i],"null");}
  int n=snprintf(out,cap,
    "{\"sampled_at\":%llu,\"firmware\":\"V0.6.0-rc1\",\"calibration\":\"V2.1-M02\","
    "\"ti\":%s,\"hi\":%s,\"to\":%s,\"ho\":%s,\"lux\":%s,\"vpd\":%s,\"dew\":%s,\"ppfd\":%s,\"dli\":%s,\"factor\":%s,\"coverage\":%lu,"
    "\"raw\":{\"ti\":%s,\"hi\":%s,\"to\":%s,\"ho\":%s,\"to_cal\":%s,\"ho_cal\":%s,\"vpd_out\":%s,\"vpd_out_cal\":%s,\"cal_range\":%d},"
    "\"outputs\":{\"light\":%s,\"fan\":%s,\"ptc\":%s,\"humidifier\":%s}}",
    (unsigned long long)s.epoch*1000ULL,b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8],b[9],(unsigned long)s.coverage,
    b[0],b[1],b[10],b[11],b[2],b[3],b[12],b[13],c.range,act[0],act[1],act[2],act[3]);
  return n>0 && (size_t)n<cap;
}
