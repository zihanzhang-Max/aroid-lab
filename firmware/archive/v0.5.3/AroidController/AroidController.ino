/*
  Aroid Lab Controller V0.5.3 - MVP-01
  ESP32-C3 / manual outputs

  Preserves the V0.2.0 local AP, web UI, sensors, recipe settings,
  2-second sampling, 5-minute RAM history, CSV export and DLI logic.
  Adds optional MQTT/TLS telemetry to the Aroid Lab cloud collector.

  Required files in this sketch folder:
    AroidController.ino
    CloudMqtt.h
    MuxBus.h       (keep the existing V0.2.0 file)
    webpage.h
    Calibration.h
    secrets.h      (your existing private local file; never commit it)

  See ManualConfig.h for the output assignments.
*/
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "MuxBus.h"
#include "webpage.h"
#include "Calibration.h"
#include "Options040.h"

#if __has_include("secrets.h")
  #include "secrets.h"
#endif

#if !AROID_LOCAL_ONLY && !AROID_CLOUD_CONFIGURED
#error "Copy your configured V0.3.1 secrets.h beside the sketch, or select local-only in Options040.h."
#endif
#ifndef AROID_WIFI_SSID
  #define AROID_WIFI_SSID ""
#endif
#ifndef AROID_WIFI_PASS
  #define AROID_WIFI_PASS ""
#endif
#ifndef AROID_CLOUD_CONFIGURED
  #define AROID_CLOUD_CONFIGURED 0
#endif

#if AROID_CLOUD_CONFIGURED && !AROID_LOCAL_ONLY
  #include "CloudMqtt.h"
  #define AROID_CLOUD_ENABLED 1
#else
  #define AROID_CLOUD_ENABLED 0
#endif

const char *WIFI_SSID = AROID_WIFI_SSID;
const char *WIFI_PASS = AROID_WIFI_PASS;
const char *AP_SSID = "Aroid-Monitor";
#ifndef AROID_AP_PASSWORD
#error "Define AROID_AP_PASSWORD (8-63 characters) in your private secrets.h."
#endif
static constexpr char AP_PASSWORD[] = AROID_AP_PASSWORD;
static_assert(sizeof(AP_PASSWORD) >= 9 && sizeof(AP_PASSWORD) <= 64, "AP password must have 8-63 characters");
const long TZ_OFFSET = 8 * 3600; // UTC+8

constexpr uint8_t SDA_PIN = 4, SCL_PIN = 5;
constexpr uint8_t MUX_ADDR = 0x70, SHT_ADDR = 0x44, BH_ADDR = 0x23;
constexpr uint8_t CH_IN = 0, CH_OUT = 1, CH_LIGHT = 2;
constexpr uint32_t SAMPLE_MS = 2000;
constexpr uint32_t HISTORY_MS = 300000;
constexpr uint32_t SAVE_MS = 300000;
constexpr uint32_t STA_START_DELAY_MS = 5000;
constexpr uint32_t STA_RETRY_MS = 30000;
constexpr size_t HISTORY_CAP = 288;

WebServer server(80);
Preferences prefs;
bool prefsOK = false;
bool busReady = false;
bool muxOK = false;
bool wifiWasConnected = false;
bool wifiStarted = false;
bool cloudTaskStarted = false;
bool ntpRequested = false;
uint32_t wifiStartAt = 0;
uint32_t lastWifiAttempt = 0;
uint32_t lastNtpAttempt = 0;
uint32_t lastCloudTaskAttempt = 0;
uint32_t lastCompleted = 0;
uint32_t lastSample = 0;
uint32_t lastHistory = 0;
uint32_t lastSave = 0;

MuxBus<TwoWire> mux(Wire, MUX_ADDR);
struct Reading {
  float ti=NAN, hi=NAN, to=NAN, ho=NAN, lux=NAN, vpd=NAN, dew=NAN;
} r;
struct Targets {
  float factor=67, dli=5, day=26, night=23, vpd=.7, hours=12;
} target;
struct Point {
  uint32_t epoch;
  float ti, hi, to, ho, lux, vpd, dew;
};
Point history[HISTORY_CAP];
size_t head=0, count=0;
struct Daily {
  uint32_t day;
  double luxSeconds;
  uint32_t validSeconds;
};
Daily daily{};
uint32_t prevMillis=0, prevEpoch=0;
float prevLux=NAN;
bool havePrev=false;

// Snapshot shared between the Arduino loop and the MQTT FreeRTOS task.
struct CloudSnapshot {
  uint32_t epoch;
  float ti, hi, to, ho, lux, vpd, dew, ppfd, dli, factor;
  uint32_t coverage;
};
CloudSnapshot cloudSnapshot{};
portMUX_TYPE cloudSnapshotMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool mqttConnected = false;
volatile uint32_t lastCloudPublishMs = 0;
TaskHandle_t cloudTaskHandle = nullptr;

uint32_t epochNow() {
  time_t t = time(nullptr);
  return (t >= 1704067200 && t < 4102444800LL) ? (uint32_t)t : 0;
}
uint32_t localDay(uint32_t t) {
  return (uint32_t)(((int64_t)t + TZ_OFFSET) / 86400);
}
String jsonNum(double x, int digits=2) {
  if (!isfinite(x)) return "null";
  return String(x, digits);
}
String csvNum(float x) {
  return isfinite(x) ? String(x,3) : String("");
}
float saturation(float t) {
  return .6108f * expf(17.27f*t/(t+237.3f));
}
uint8_t crc8(const uint8_t *data, size_t n) {
  uint8_t crc=0xff;
  for(size_t i=0;i<n;i++) {
    crc ^= data[i];
    for(int b=0;b<8;b++)
      crc = (crc&0x80) ? (uint8_t)((crc<<1)^0x31) : (uint8_t)(crc<<1);
  }
  return crc;
}
bool command(uint8_t addr, uint8_t c) {
  Wire.beginTransmission(addr);
  Wire.write(c);
  return Wire.endTransmission()==0;
}
bool readSHT(uint8_t addr,float &t,float &h) {
  t=h=NAN;
  Wire.beginTransmission(addr);
  Wire.write(0x24);
  Wire.write(0x00);
  if(Wire.endTransmission()!=0) return false;
  delay(20);
  if(Wire.requestFrom(addr,(uint8_t)6)!=6) {
    while(Wire.available()) Wire.read();
    return false;
  }
  uint8_t d[6];
  for(auto &b:d) b=(uint8_t)Wire.read();
  if(crc8(d,2)!=d[2] || crc8(d+3,2)!=d[5]) return false;
  t=-45.0f+175.0f*((d[0]<<8)|d[1])/65535.0f;
  h=100.0f*((d[3]<<8)|d[4])/65535.0f;
  return true;
}
float readLux() {
  if(!command(BH_ADDR,0x01) || !command(BH_ADDR,0x20)) return NAN;
  delay(190);
  if(Wire.requestFrom(BH_ADDR,(uint8_t)2)!=2) {
    while(Wire.available()) Wire.read();
    return NAN;
  }
  uint16_t hi=Wire.read(), lo=Wire.read();
  uint16_t raw=(hi<<8)|lo;
  if(raw==0xffff) return NAN;
  return raw/1.2f;
}
void saveDaily() {
  if(prefsOK && daily.day) prefs.putBytes("daily",&daily,sizeof(daily));
}
void updateDLI(uint32_t nowMs, uint32_t epoch) {
  if(!epoch) { havePrev=false; return; }
  uint32_t day=localDay(epoch);
  if(daily.day!=day) {
    daily={day,0,0};
    saveDaily();
  }
  if(havePrev && localDay(prevEpoch)==day && epoch>=prevEpoch &&
     isfinite(prevLux) && isfinite(r.lux)) {
    uint32_t ms=nowMs-prevMillis;
    double sec=ms/1000.0;
    if(ms<=2*SAMPLE_MS && ms>0 && fabs((double)(epoch-prevEpoch)-sec)<3) {
      daily.luxSeconds+=(prevLux+r.lux)*0.5*sec;
      daily.validSeconds+=(uint32_t)(sec+0.5);
    }
  }
  havePrev=isfinite(r.lux);
  prevMillis=nowMs;
  prevEpoch=epoch;
  prevLux=r.lux;
}
bool initBus() {
  busReady=Wire.begin(SDA_PIN,SCL_PIN,100000);
  if(busReady) Wire.setTimeOut(50);
  return busReady;
}
bool readChannelSHT(uint8_t channel, float &t, float &h) {
  t=h=NAN;
  bool selected=mux.select(channel);
  bool ok=selected && readSHT(SHT_ADDR,t,h);
  bool closed=mux.clear();
  if(!selected || !closed) muxOK=false;
  if(!ok || !closed) { t=h=NAN; return false; }
  return true;
}
float readChannelLux() {
  bool selected=mux.select(CH_LIGHT);
  float lux=selected ? readLux() : NAN;
  bool closed=mux.clear();
  if(!selected || !closed) muxOK=false;
  return closed ? lux : NAN;
}
void updateCloudSnapshot(uint32_t epoch) {
  CloudSnapshot next{};
  next.epoch=epoch;
  next.ti=r.ti; next.hi=r.hi; next.to=r.to; next.ho=r.ho;
  next.lux=r.lux; next.vpd=r.vpd; next.dew=r.dew;
  next.factor=target.factor;
  next.ppfd=isfinite(r.lux) && target.factor>0 ? r.lux/target.factor : NAN;
  bool known=epoch && daily.day==localDay(epoch);
  next.dli=known ? (float)(daily.luxSeconds/target.factor/1e6) : NAN;
  next.coverage=known ? daily.validSeconds : 0;
  portENTER_CRITICAL(&cloudSnapshotMux);
  cloudSnapshot=next;
  portEXIT_CRITICAL(&cloudSnapshotMux);
}
void sendJSON(const String &s);
#include "ManualWeb.h"
void sample() {
  r=Reading{};
  if(!busReady) initBus();
  muxOK=busReady && mux.clear();
  if(muxOK) {
    readChannelSHT(CH_IN,r.ti,r.hi);
    readChannelSHT(CH_OUT,r.to,r.ho);
    r.lux=readChannelLux();
  }
  r.vpd=r.dew=NAN;
  if(isfinite(r.ti)&&isfinite(r.hi)) {
    r.vpd=saturation(r.ti)*(1-r.hi/100.0f);
    if(r.hi>0) {
      float g=logf(r.hi/100.0f)+17.27f*r.ti/(237.3f+r.ti);
      r.dew=237.3f*g/(17.27f-g);
    }
  }
  uint32_t now=millis(), epoch=epochNow();
  manual::onSample(r.ti,muxOK);
  lastCompleted=now;
  updateDLI(now,epoch);
  if(!count || now-lastHistory>=HISTORY_MS) {
    history[head]={epoch,r.ti,r.hi,r.to,r.ho,r.lux,r.vpd,r.dew};
    head=(head+1)%HISTORY_CAP;
    if(count<HISTORY_CAP) count++;
    lastHistory=now;
  }
  if(now-lastSave>=SAVE_MS) { saveDaily(); lastSave=now; }
  updateCloudSnapshot(epoch);
  const Cal040 c=correct040(r.to,r.ho);
  Serial.printf("[M02] CH1 %.3f C %.3f %% | VPD raw %.4f cal %.4f | range %d\n",c.t,c.h,c.rawVpd,c.vpd,c.range);
  Serial.printf("[SENSOR] MUX %s | CH0 IN %.2f C %.2f %% | CH1 OUT %.2f C %.2f %% | CH2 Lux %.1f | VPD %.3f | DLI %.3f\n",
    muxOK?"OK":"ERR",r.ti,r.hi,r.to,r.ho,r.lux,r.vpd,
    epoch?daily.luxSeconds/target.factor/1e6:NAN);
}
void sendJSON(const String &s) {
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json; charset=utf-8",s);
}
void state() {
  uint32_t e=epochNow();
  bool known=e&&daily.day==localDay(e);
  String s="{"; s.reserve(960);
  s+="\"ti\":"+jsonNum(r.ti)+",\"hi\":"+jsonNum(r.hi)+",\"to\":"+jsonNum(r.to)+",\"ho\":"+jsonNum(r.ho);
  s+=",\"lux\":"+jsonNum(r.lux,1)+",\"vpd\":"+jsonNum(r.vpd,3)+",\"dew\":"+jsonNum(r.dew);
  s+=",\"ppfd\":"+jsonNum(r.lux/target.factor,1)+",\"dli\":"+jsonNum(known?daily.luxSeconds/target.factor/1e6:NAN,3);
  s+=",\"coverage\":"+String(known?daily.validSeconds:0)+",\"epoch\":"+String(e)+",\"tz\":"+String(TZ_OFFSET);
  s+=",\"factor\":"+jsonNum(target.factor)+",\"targetDli\":"+jsonNum(target.dli)+",\"day\":"+jsonNum(target.day)+",\"night\":"+jsonNum(target.night)+",\"targetVpd\":"+jsonNum(target.vpd)+",\"hours\":"+jsonNum(target.hours);
  char extras[160];
  if(calFields040(extras,sizeof(extras),r.to,r.ho)) s+=extras;
  s+=",\"version\":\"V0.5.3\",\"mux\":"+String(muxOK?"true":"false");
  s+=",\"ageMs\":"+String(millis()-lastCompleted)+",\"sampleMs\":"+String(SAMPLE_MS);
  s+=",\"wifi\":"+String(WiFi.status()==WL_CONNECTED?"true":"false");
  s+=",\"cloudConfigured\":"+String(AROID_CLOUD_ENABLED?"true":"false");
  s+=",\"mqtt\":"+String(mqttConnected?"true":"false");
  s+=",\"lastCloudPublishMs\":"+String(lastCloudPublishMs);
  s+="}";
  sendJSON(s);
}
bool parseFloatArg(const char *key,float lo,float hi,float &out) {
  if(!server.hasArg(key)) return false;
  String s=server.arg(key); char *end=nullptr;
  float v=strtof(s.c_str(),&end);
  if(end==s.c_str()||*end!='\0'||!isfinite(v)||v<lo||v>hi) return false;
  out=v;
  return true;
}
void setTargets() {
  Targets t=target;
  if(!parseFloatArg("factor",10,300,t.factor)||!parseFloatArg("dli",.1,20,t.dli)||
     !parseFloatArg("day",15,35,t.day)||!parseFloatArg("night",10,35,t.night)||
     !parseFloatArg("vpd",.1,3,t.vpd)||!parseFloatArg("hours",1,23,t.hours)) {
    server.send(400,"text/plain","Invalid parameters"); return;
  }
  target=t;
  if(prefsOK) prefs.putBytes("targets",&target,sizeof(target));
  updateCloudSnapshot(epochNow());
  sendJSON("{\"ok\":true}");
}
void syncClock() {
  if(epochNow()) { sendJSON("{\"ok\":true}"); return; }
  String s=server.arg("epoch"); char *end=nullptr;
  unsigned long v=strtoul(s.c_str(),&end,10);
  if(end==s.c_str()||*end||v<1704067200UL||v>=4102444800UL) {
    server.send(400,"text/plain","Invalid time"); return;
  }
  struct timeval tv={(time_t)v,0};
  if(settimeofday(&tv,nullptr)!=0) { server.send(500,"text/plain","Clock error"); return; }
  havePrev=false;
  updateCloudSnapshot((uint32_t)v);
  sendJSON("{\"ok\":true}");
}
void historyJSON() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200,"application/json"," ");
  server.sendContent("[");
  for(size_t i=0;i<count;i++) {
    const Point &p=history[(head+HISTORY_CAP-count+i)%HISTORY_CAP];
    const Cal040 c=correct040(p.to,p.ho);
    String s=i?",[":"[";
    s+=String(p.epoch)+","+jsonNum(p.ti)+","+jsonNum(p.hi)+","+jsonNum(p.to)+","+jsonNum(p.ho)+","+jsonNum(p.lux,1)+","+jsonNum(p.vpd,3)+","+jsonNum(p.dew)+","+jsonNum(c.t,3)+","+jsonNum(c.h,3)+","+jsonNum(c.rawVpd,4)+","+jsonNum(c.vpd,4)+"]";
    server.sendContent(s);
  }
  server.sendContent("]");
  server.sendContent("");
}
void exportCSV() {
  server.sendHeader("Content-Disposition","attachment; filename=aroid_history.csv");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200,"text/csv; charset=utf-8","");
  server.sendContent("epoch_utc,inside_C,inside_RH_pct,outside_C,outside_RH_pct,lux,air_vpd_kPa,dew_C,to_cal,ho_cal,vpd_out,vpd_out_cal,cal_range\r\n");
  for(size_t i=0;i<count;i++) {
    const Point &p=history[(head+HISTORY_CAP-count+i)%HISTORY_CAP];
    const Cal040 c=correct040(p.to,p.ho);
    String s=(p.epoch?String(p.epoch):String(""))+","+csvNum(p.ti)+","+csvNum(p.hi)+","+csvNum(p.to)+","+csvNum(p.ho)+","+csvNum(p.lux)+","+csvNum(p.vpd)+","+csvNum(p.dew)+","+csvNum(c.t)+","+csvNum(c.h)+","+csvNum(c.rawVpd)+","+csvNum(c.vpd)+","+String(c.range)+"\r\n";
    server.sendContent(s);
  }
  server.sendContent("");
}
bool ack(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission()==0;
}
void scanBus() {
  Serial.println("[I2C] GPIO4 SDA, GPIO5 SCL, 100 kHz");
  if(!busReady || !mux.clear()) {
    Serial.println("[I2C] PCA9548A 0x70: not responding / bus fault");
    return;
  }
  Serial.println("[I2C] PCA9548A 0x70: OK");
  const uint8_t addresses[]={SHT_ADDR,SHT_ADDR,BH_ADDR};
  for(uint8_t ch=0;ch<3;ch++) {
    bool found=mux.select(ch) && ack(addresses[ch]);
    Serial.printf("[I2C] CH%u expected 0x%02X: %s\n",ch,addresses[ch],found?"ACK":"MISSING");
    if(!mux.clear()) { Serial.println("[I2C] MUX clear failed; check bus / power cycle"); break; }
  }
}
void initAccessPoint() {
  if(WiFi.softAP(AP_SSID,AP_PASSWORD)) {
    Serial.printf("[AP] SSID: %s\n",AP_SSID);
    Serial.print("[AP] IP: "); Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("[AP] Start failed; local AP unavailable");
  }
}
const char *resetReasonName() {
  switch(esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_EXT: return "EXTERNAL";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    default: return "OTHER";
  }
}
void diagnostics() {
  String s="{"; s.reserve(384);
  s+="\"version\":\"V0.5.3\",\"uptimeMs\":"+String(millis());
  s+=",\"resetReason\":\""+String(resetReasonName())+"\"";
  s+=",\"freeHeap\":"+String(ESP.getFreeHeap());
  s+=",\"minFreeHeap\":"+String(ESP.getMinFreeHeap());
  s+=",\"busReady\":"+String(busReady?"true":"false");
  s+=",\"muxOK\":"+String(muxOK?"true":"false");
  s+=",\"wifiConnected\":"+String(WiFi.status()==WL_CONNECTED?"true":"false");
  s+=",\"cloudConfigured\":"+String(AROID_CLOUD_ENABLED?"true":"false");
  s+=",\"mqttConnected\":"+String(mqttConnected?"true":"false");
  s+=",\"lastCloudPublishMs\":"+String(lastCloudPublishMs);
  s+="}";
  sendJSON(s);
}

#if AROID_CLOUD_ENABLED
bool jsonFloat(float value, char *out, size_t cap, uint8_t digits) {
  if(!isfinite(value)) return snprintf(out,cap,"null")>0;
  return snprintf(out,cap,"%.*f",digits,(double)value)>0;
}
bool buildTelemetryPayload(char *out, size_t cap) {
  CloudSnapshot snap;
  portENTER_CRITICAL(&cloudSnapshotMux);
  snap=cloudSnapshot;
  portEXIT_CRITICAL(&cloudSnapshotMux);
  char ti[24],hi[24],to[24],ho[24],lux[24],vpd[24],dew[24],ppfd[24],dli[24],factor[24];
  if(!jsonFloat(snap.ti,ti,sizeof(ti),2) || !jsonFloat(snap.hi,hi,sizeof(hi),2) ||
     !jsonFloat(snap.to,to,sizeof(to),2) || !jsonFloat(snap.ho,ho,sizeof(ho),2) ||
     !jsonFloat(snap.lux,lux,sizeof(lux),1) || !jsonFloat(snap.vpd,vpd,sizeof(vpd),3) ||
     !jsonFloat(snap.dew,dew,sizeof(dew),2) || !jsonFloat(snap.ppfd,ppfd,sizeof(ppfd),1) ||
     !jsonFloat(snap.dli,dli,sizeof(dli),3) || !jsonFloat(snap.factor,factor,sizeof(factor),1)) return false;
  char extras[160]={0};
#if AROID_MQTT_EXTRAS
  if(!calFields040(extras,sizeof(extras),snap.to,snap.ho)) return false;
#endif
  int n=snprintf(out,cap,
    "{\"epoch\":%lu,\"ti\":%s,\"hi\":%s,\"to\":%s,\"ho\":%s,\"lux\":%s,\"vpd\":%s,\"dew\":%s,\"ppfd\":%s,\"dli\":%s,\"coverage\":%lu,\"factor\":%s%s}",
    (unsigned long)snap.epoch,ti,hi,to,ho,lux,vpd,dew,ppfd,dli,(unsigned long)snap.coverage,factor,extras);
  return n>0 && (size_t)n<cap;
}
void cloudTask(void *parameter) {
  (void)parameter;
  AroidMqtt mqtt;
  uint32_t lastPublish=0, lastStatus=0, lastAttempt=0;
  Serial.println("[CLOUD] Task started; local web loop remains independent");
  for(;;) {
    if(WiFi.status()!=WL_CONNECTED || !epochNow()) {
      if(mqtt.isConnected()) mqtt.stop();
      mqttConnected=false;
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if(!mqtt.isConnected()) {
      mqttConnected=false;
      if(lastAttempt && millis()-lastAttempt<15000) {
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      lastAttempt=millis();
      Serial.println("[CLOUD] Connecting MQTT/TLS");
      if(!mqtt.connect()) {
        Serial.println("[CLOUD] TLS/MQTT connection failed; retry in 15s");
        vTaskDelay(pdMS_TO_TICKS(1000));
        continue;
      }
      mqttConnected=true;
      if(!mqtt.publishStatus(true)) {
        mqtt.stop(); mqttConnected=false;
        Serial.println("[CLOUD] Initial status publish failed");
        continue;
      }
      lastStatus=millis();
      lastPublish=0;
      Serial.println("[CLOUD] MQTT connected; retained online status sent");
    }
    if(!mqtt.service()) {
      mqtt.stop(); mqttConnected=false;
      Serial.println("[CLOUD] Connection lost; reconnect scheduled");
      continue;
    }
    uint32_t now=millis();
    if(now-lastPublish>=SAMPLE_MS) {
      char payload[512];
      if(buildTelemetryPayload(payload,sizeof(payload)) && mqtt.publishTelemetry(payload)) {
        lastCloudPublishMs=now;
        lastPublish=now;
        Serial.println("[CLOUD] Telemetry sent (QoS 0)");
      } else {
        mqtt.stop(); mqttConnected=false;
        Serial.println("[CLOUD] Telemetry publish failed");
      }
    }
    if(now-lastStatus>=30000) {
      if(mqtt.publishStatus(true)) lastStatus=now;
      else { mqtt.stop(); mqttConnected=false; }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
#endif

void serviceStation() {
  if(strlen(WIFI_SSID)==0) return;
  uint32_t now=millis();
  if(!wifiStarted && now>=STA_START_DELAY_MS) {
    WiFi.setAutoReconnect(false);
    WiFi.begin(WIFI_SSID,WIFI_PASS);
    wifiStarted=true;
    lastWifiAttempt=now;
    Serial.println("[WIFI] STA connection started; local AP remains enabled");
  }
  bool connected=WiFi.status()==WL_CONNECTED;
  if(connected && !wifiWasConnected) {
    Serial.print("[WIFI] Connected; LAN IP: "); Serial.println(WiFi.localIP());
    wifiWasConnected=true;
    ntpRequested=false;
    lastNtpAttempt=0;
  } else if(!connected && wifiWasConnected) {
    Serial.println("[WIFI] STA disconnected; local AP remains enabled");
    wifiWasConnected=false;
  }
  if(!connected && wifiStarted && now-lastWifiAttempt>=STA_RETRY_MS) {
    WiFi.disconnect(false,false);
    WiFi.begin(WIFI_SSID,WIFI_PASS);
    lastWifiAttempt=now;
    Serial.println("[WIFI] Retrying STA connection");
  }
  if(connected && !epochNow() && (!ntpRequested || now-lastNtpAttempt>=60000)) {
    configTime(0,0,"pool.ntp.org","time.nist.gov");
    ntpRequested=true;
    lastNtpAttempt=now;
    Serial.println("[TIME] NTP synchronization requested");
  }
#if AROID_CLOUD_ENABLED
  if(connected && epochNow() && !cloudTaskStarted &&
     (!lastCloudTaskAttempt || now-lastCloudTaskAttempt>=30000)) {
    lastCloudTaskAttempt=now;
    BaseType_t created=xTaskCreate(cloudTask,"aroid-mqtt",12288,nullptr,1,&cloudTaskHandle);
    if(created==pdPASS) {
      cloudTaskStarted=true;
      Serial.println("[CLOUD] MQTT task created");
    } else {
      Serial.println("[CLOUD] MQTT task allocation failed; local monitoring continues");
    }
  }
#endif
}

void setup() {
  manual::earlyOff();
  Serial.begin(115200);
  delay(500); // Do not wait indefinitely for USB CDC / Serial Monitor.
  Serial.println();
  Serial.println("====================================");
  Serial.println(" Aroid Lab Controller V0.5.3");
  Serial.println(" Local-first startup / manual outputs");
  Serial.printf(" Reset reason: %s\n",resetReasonName());
  Serial.printf(" Free heap at boot: %u bytes\n",(unsigned)ESP.getFreeHeap());
  Serial.println("====================================");

  // Restore targets and DLI only. The fixed AP password ignores legacy NVS.
  // A failed NVS open must never prevent local AP startup.
  prefsOK=prefs.begin("aroid02",false);
  if(prefsOK) {
    if(prefs.getBytesLength("targets")==sizeof(target)) prefs.getBytes("targets",&target,sizeof(target));
    if(!isfinite(target.factor)||target.factor<10||target.factor>300 ||
       !isfinite(target.dli)||target.dli<.1f||target.dli>20 ||
       !isfinite(target.day)||target.day<15||target.day>35 ||
       !isfinite(target.night)||target.night<10||target.night>35 ||
       !isfinite(target.vpd)||target.vpd<.1f||target.vpd>3 ||
       !isfinite(target.hours)||target.hours<1||target.hours>23) target=Targets{};
    if(prefs.getBytesLength("daily")==sizeof(daily)) prefs.getBytes("daily",&daily,sizeof(daily));
    if(!isfinite(daily.luxSeconds)||daily.luxSeconds<0) daily=Daily{};
  } else {
    Serial.println("[NVS] Preferences unavailable; defaults will be used");
  }

  // Start the AP and web server before touching I2C or attempting STA/MQTT.
  WiFi.mode(strlen(WIFI_SSID)?WIFI_AP_STA:WIFI_AP);
  WiFi.setSleep(false);
  initAccessPoint();

  server.on("/",HTTP_GET,[](){server.sendHeader("Cache-Control","no-store");server.sendHeader("X-Frame-Options","DENY");server.send_P(200,"text/html; charset=utf-8",PAGE);});
  server.on("/api/state",HTTP_GET,state);
  server.on("/api/history",HTTP_GET,historyJSON);
  server.on("/api/config",HTTP_POST,setTargets);
  server.on("/api/time",HTTP_POST,syncClock);
  server.on("/api/diagnostics",HTTP_GET,diagnostics);
  server.on("/history.csv",HTTP_GET,exportCSV);
  manual::begin();
  server.begin();
  Serial.println("[BOOT] LOCAL_WEB_READY http://192.168.4.1");

  // I2C failures are isolated from AP and web availability.
  busReady=initBus();
  if(busReady) scanBus();
  else Serial.println("[I2C] Wire.begin failed; AP/web remain available");

  sample();
  lastSample=millis();
  Serial.println("[BOOT] READY; sampling every 2000 ms; history every 300000 ms");
}

void loop() {
  server.handleClient();
  serviceStation();
  uint32_t now=millis();
  if(now-lastSample>=SAMPLE_MS) {
    lastSample=now;
    sample();
  }
  delay(2);
}
