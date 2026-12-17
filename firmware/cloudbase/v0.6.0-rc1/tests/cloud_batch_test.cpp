#include "../AroidController/CloudBatch.h"
#include <assert.h>
#include <string.h>
int main(){
  CloudSample b[CLOUD_BATCH_CAP]{};
  CloudSample s{1797495900,24.5f,78.0f,21.3f,55.2f,3500.0f,.68f,20.4f,52.2f,1.8f,67.f,3600,0,100,0,0};
  assert(cloudCanAppend(b,0,s));b[0]=s;assert(!cloudCanAppend(b,1,s));s.epoch+=2;assert(cloudCanAppend(b,1,s));
  s.epoch=(cloudBucket(b[0].epoch)+1)*300;assert(!cloudCanAppend(b,1,s));assert(!cloudCanAppend(b,CLOUD_BATCH_CAP,s));
  char json[1024],tiny[8];assert(cloudSampleJSON(b[0],json,sizeof json));assert(!cloudSampleJSON(b[0],tiny,sizeof tiny));
  puts(json);s=b[0];s.epoch+=2;s.to=NAN;s.ho=NAN;s.lux=NAN;s.ppfd=NAN;s.light=-1;assert(cloudSampleJSON(s,json,sizeof json));assert(strstr(json,"\"to\":null"));assert(strstr(json,"\"light\":null"));puts(json);
}
