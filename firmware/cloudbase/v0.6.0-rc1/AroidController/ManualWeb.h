#pragma once
#include <freertos/semphr.h>
#include "ManualLogic.h"
#include <esp_wifi.h>
#include <esp_wifi_ap_get_sta_list.h>
namespace manual {
static ManualLogic ctl;
static SemaphoreHandle_t guard=nullptr;
static bool ready=false;
static const char *headers[]={"X-Aroid-Action","Origin"};
// Allow only clients associated with the device hotspot and using its DHCP.
static bool localControl(){
  IPAddress ap=WiFi.softAPIP(),peer=server.client().remoteIP();
  if(ap==IPAddress(0,0,0,0)||server.client().localIP()!=ap)return false;
  String host=ap.toString();
  if(server.hostHeader()!=host&&server.hostHeader()!=host+":80")return false;
  wifi_sta_list_t stations{};
  wifi_sta_mac_ip_list_t leases{};
  if(esp_wifi_ap_get_sta_list(&stations)!=ESP_OK ||
     esp_wifi_ap_get_sta_list_with_ip(&stations,&leases)!=ESP_OK)return false;
  for(int i=0;i<leases.num;i++)
    if(leases.sta[i].ip.addr && IPAddress(leases.sta[i].ip.addr)==peer)return true;
  return false;
}
static void low(int pin){pinMode(pin,OUTPUT);digitalWrite(pin,LOW);}
static void earlyOff(){
  low(HEAT_PIN);low(MIST_PIN);low(EXHAUST_PIN);low(LIGHT_PIN);
}
static void drive(uint32_t now){
  digitalWrite(HEAT_PIN,ctl.heatLevel(now)?HIGH:LOW);
  digitalWrite(MIST_PIN,ctl.mist?HIGH:LOW);
  digitalWrite(EXHAUST_PIN,ctl.fan?HIGH:LOW);
#if AL_LAMP_PWM
  static int prev=-1;
  if(prev!=ctl.light){
    if(!ledcWrite(LIGHT_PIN,(ctl.light*255+50)/100)){
      ctl.stop("灯 PWM 故障，输出已锁定");ready=false;
      ledcDetach(LIGHT_PIN);earlyOff();return;
    }
    prev=ctl.light;
  }
#else
  digitalWrite(LIGHT_PIN,ctl.light?HIGH:LOW);
#endif
}
static void runner(void*){
  for(;;){
    xSemaphoreTake(guard,portMAX_DELAY);
    if(ready){uint32_t n=millis();ctl.tick(n);drive(n);}
    xSemaphoreGive(guard);
    vTaskDelay(pdMS_TO_TICKS(10)+1);
  }
}
static void onSample(float temp,bool ok){
  if(!guard)return;
  xSemaphoreTake(guard,portMAX_DELAY);
  ctl.sense(millis(),temp,ok);
  xSemaphoreGive(guard);
}
// Copy commanded output under the same mutex as the local controller.
static void snapshotOutputs(int16_t &light,int16_t &fan,int16_t &heat,int16_t &mist){
  light=fan=heat=mist=-1;
  if(!guard)return;
  xSemaphoreTake(guard,portMAX_DELAY);
  if(ready){light=ctl.light;fan=ctl.fan?100:0;heat=ctl.heat;mist=ctl.mist?100:0;}
  xSemaphoreGive(guard);
}
static String stateJSON(){
  if(!guard)return "{\"ready\":0}";
  xSemaphoreTake(guard,portMAX_DELAY);
  ManualLogic a=ctl;bool ok=ready;uint32_t n=millis();
  xSemaphoreGive(guard);
  char b[500];
  snprintf(b,sizeof b,"{\"ready\":%d,\"L\":%d,\"M\":%d,\"H\":%d,\"F\":%d,\"heater\":%d,\"pwm\":%d,\"safeT\":%d,\"hLeft\":%u,\"mLeft\":%u,\"note\":\"%s\"}",
    (int)ok,a.light,a.mist?100:0,a.heat,a.fan?100:0,AL_HEAT_ENABLE,AL_LAMP_PWM,(int)a.healthy(n),
    a.heat?HEAT_SECONDS-min((unsigned)((n-a.heatStart)/1000),HEAT_SECONDS):0U,
    a.mist?MIST_SECONDS-min((unsigned)((n-a.mistStart)/1000),MIST_SECONDS):0U,a.notice);
  String result(b); result.remove(result.length()-1);
  result+=localControl()?",\"canWrite\":true}":",\"canWrite\":false}";
  return result;
}
static void handle(){
  server.sendHeader("Cache-Control","no-store");
  if(!guard){server.send(503,"text/plain","offline");return;}
  if(!localControl() || server.header("X-Aroid-Action")!="manual" ||
      server.header("Origin")!=String("http://")+WiFi.softAPIP().toString()){server.send(403,"text/plain","locked");return;}
  String k=server.arg("k"),v=server.arg("v");
  if(server.args()!=2||k.length()!=1||!v.length()||v.length()>3){server.send(400,"text/plain","invalid");return;}
  for(size_t i=0;i<v.length();i++)if(v[i]<'0'||v[i]>'9'){server.send(400,"text/plain","invalid");return;}
  xSemaphoreTake(guard,portMAX_DELAY);
  uint32_t n=millis();
  bool accepted=ready && ctl.command(k[0],v.toInt(),n);
  if(accepted){drive(n);accepted=ready;}
  xSemaphoreGive(guard);
  if(!accepted){server.send(409,"text/plain","blocked");return;}
  server.send(200,"application/json",stateJSON());
}
static void begin(){
  server.collectHeaders(headers,2);
  server.on("/api/manual",HTTP_POST,handle);
  server.on("/api/manual",HTTP_GET,[](){sendJSON(stateJSON());});
  guard=xSemaphoreCreateMutex();
  if(!guard)return;
#if AL_LAMP_PWM
  if(!ledcAttach(LIGHT_PIN,LIGHT_HZ,8)||!ledcWrite(LIGHT_PIN,0)){ledcDetach(LIGHT_PIN);earlyOff();return;}
#endif
  ready=true;
  if(xTaskCreate(runner,"al-manual",4096,nullptr,3,nullptr)!=pdPASS){ready=false;earlyOff();}
}
}
