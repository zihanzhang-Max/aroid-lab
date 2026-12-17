#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
// HTTPS only. No insecure TLS, redirects, or secret logging.
inline int postAroidBatch(const char *json){
  if(WiFi.status()!=WL_CONNECTED || !json) return -1;
  if(strncmp(AROID_CLOUD_URL,"https://",8)!=0 || strlen(AROID_DEVICE_KEY)!=64) return -2;
  WiFiClientSecure tls;
  tls.setCACert(AROID_CLOUD_CA_CERT);
  tls.setHandshakeTimeout(8);
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(5000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(tls,AROID_CLOUD_URL)) return -3;
  http.addHeader("Content-Type","application/json");
  http.addHeader("X-Device-Key",AROID_DEVICE_KEY);
  int code=http.POST((uint8_t*)json,strlen(json));
  // Current milestone is telemetry-only. No response can actuate a GPIO.
  http.end();
  return code;
}
