#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
// This transport is an adapter only; call from the existing network worker, never a timing-critical safety loop.
// Supply the verified gateway root CA, endpoint, random per-device key and complete JSON from the existing firmware.
inline bool postAroidBatch(const char* url,const char* ca,const char* key,const String& json,String& response){
  if(WiFi.status()!=WL_CONNECTED||!url||!ca||!key||strlen(key)<43||strncmp(url,"https://",8)!=0)return false;
  WiFiClientSecure tls;tls.setCACert(ca);HTTPClient http;http.setConnectTimeout(2500);http.setTimeout(3500);
  if(!http.begin(tls,url))return false;http.addHeader("Content-Type","application/json");http.addHeader("X-Device-Key",key);
  int code=http.POST(json);response=code>0?http.getString():String();http.end();return code==200||code==201;
}
