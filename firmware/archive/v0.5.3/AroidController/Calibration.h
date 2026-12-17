#pragma once
#include <math.h>
#include <stdio.h>
#include <stdint.h>
// V2.1 M02. Frozen robust affine fits on 763 paired 5-min windows.
// Inputs are always uncorrected CH1. No access to CH0 or live learning.
struct Cal040 {
  float t,h,rawVpd,vpd;
  int range; // -1 invalid, 0 extrapolation, 1 within marginal training ranges
};
inline float air040(float t,float h){
  return .6108f*expf(17.27f*t/(t+237.3f))*(1.0f-h*.01f);
}
inline Cal040 correct040(float t,float h){
  if(!isfinite(t)||!isfinite(h)||h<0||h>100||t< -40||t>125)
    return {NAN,NAN,NAN,NAN,-1};
  // Limit the offset, not the sensor reading, outside the training domain.
  float tx=fminf(22.854867f,fmaxf(16.772867f,t));
  float hx=fminf(62.09180f,fmaxf(41.83120f,h));
  float tc=t+(.03578779f*tx-.34636295f);
  float hc=fmaxf(0.0f,h+(-.02115266f*hx-2.56161639f));
  return {tc,hc,air040(t,h),air040(tc,hc),(tx==t&&hx==h)?1:0};
}
// Append to an open JSON object. Keep NaN out of JSON.
inline bool calFields040(char *dst,size_t cap,float t,float h){
  Cal040 c=correct040(t,h);
  int n;
  if(c.range<0)
    n=snprintf(dst,cap,",\"to_cal\":null,\"ho_cal\":null,\"vpd_out\":null,\"vpd_out_cal\":null,\"cal_range\":-1");
  else
    n=snprintf(dst,cap,",\"to_cal\":%.3f,\"ho_cal\":%.3f,\"vpd_out\":%.4f,\"vpd_out_cal\":%.4f,\"cal_range\":%d",c.t,c.h,c.rawVpd,c.vpd,c.range);
  return n>0 && (size_t)n<cap;
}
