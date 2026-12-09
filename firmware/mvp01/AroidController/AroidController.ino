/* Aroid Controller V0.2.0 | MVP-01 | ESP32-C3 | monitoring only
   Arduino ESP32 core 3.x; no third-party libraries.
   All sensor power and I2C pull-ups must be 3.3 V.
   Local AP password is generated and saved; read it in Serial Monitor.
*/
#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>
#include <esp_random.h>
#include "MuxBus.h"
#include "webpage.h"
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef AROID_WIFI_SSID
#define AROID_WIFI_SSID ""
#endif
#ifndef AROID_WIFI_PASS
#define AROID_WIFI_PASS ""
#endif

const char *WIFI_SSID = AROID_WIFI_SSID; // Optional local secrets.h
const char *WIFI_PASS = AROID_WIFI_PASS;
const char *AP_SSID = "Aroid-Monitor";
String apPassword; // Device-generated, never committed
const long TZ_OFFSET = 8 * 3600; // UTC+8; adjust if needed
constexpr uint8_t SDA_PIN = 4, SCL_PIN = 5;
constexpr uint8_t MUX_ADDR = 0x70, SHT_ADDR = 0x44, BH_ADDR = 0x23;
constexpr uint8_t CH_IN = 0, CH_OUT = 1, CH_LIGHT = 2;
constexpr uint32_t SAMPLE_MS = 2000, HISTORY_MS = 300000, SAVE_MS = 300000;
constexpr size_t HISTORY_CAP = 288;
WebServer server(80);
Preferences prefs;
bool prefsOK = false, wifiWasConnected = false;
bool busReady = false, muxOK = false;
uint32_t lastCompleted = 0;
MuxBus<TwoWire> mux(Wire, MUX_ADDR);
struct Reading { float ti=NAN, hi=NAN, to=NAN, ho=NAN, lux=NAN, vpd=NAN, dew=NAN; } r;
struct Targets { float factor=67, dli=5, day=26, night=23, vpd=.7, hours=12; } target;
struct Point { uint32_t epoch; float ti, hi, to, ho, lux, vpd, dew; };
Point history[HISTORY_CAP];
size_t head=0, count=0;
struct Daily { uint32_t day; double luxSeconds; uint32_t validSeconds; };
Daily daily{};
uint32_t lastSample=0, lastHistory=0, lastSave=0;
uint32_t prevMillis=0, prevEpoch=0;
float prevLux=NAN;
bool havePrev=false;

uint32_t epochNow() { time_t t=time(nullptr); return t>=1704067200 && t<4102444800LL ? (uint32_t)t : 0; }
uint32_t localDay(uint32_t t) { return (uint32_t)(((int64_t)t + TZ_OFFSET)/86400); }
String jsonNum(double x, int digits=2) { if (!isfinite(x)) return "null"; return String(x,digits); }
String csvNum(float x) { return isfinite(x) ? String(x,3) : String(""); }
float saturation(float t) { return .6108f*expf(17.27f*t/(t+237.3f)); }
uint8_t crc8(const uint8_t *data, size_t n) {
  uint8_t crc=0xff;
  for(size_t i=0;i<n;i++){ crc^=data[i]; for(int b=0;b<8;b++) crc=(crc&0x80)?(uint8_t)((crc<<1)^0x31):(uint8_t)(crc<<1); }
  return crc;
}
bool command(uint8_t addr, uint8_t c) { Wire.beginTransmission(addr); Wire.write(c); return Wire.endTransmission()==0; }
bool readSHT(uint8_t addr,float &t,float &h) {
  t=h=NAN;
  Wire.beginTransmission(addr); Wire.write(0x24); Wire.write(0x00);
  if(Wire.endTransmission()!=0) return false;
  delay(20);
  if(Wire.requestFrom(addr,(uint8_t)6)!=6) { while(Wire.available()) Wire.read(); return false; }
  uint8_t d[6]; for(auto &b:d) b=(uint8_t)Wire.read();
  if(crc8(d,2)!=d[2] || crc8(d+3,2)!=d[5]) return false;
  t=-45.0f+175.0f*((d[0]<<8)|d[1])/65535.0f;
  h=100.0f*((d[3]<<8)|d[4])/65535.0f;
  return true;
}
float readLux() {
  // One-shot high-resolution mode; reissue command each sample to recover after a disconnect.
  if(!command(BH_ADDR,0x01) || !command(BH_ADDR,0x20)) return NAN;
  delay(190);
  if(Wire.requestFrom(BH_ADDR,(uint8_t)2)!=2) { while(Wire.available()) Wire.read(); return NAN; }
  uint16_t hi=Wire.read(), lo=Wire.read();
  uint16_t raw=(hi<<8)|lo;
  if(raw==0xffff) return NAN; // saturated: do not treat as valid light data
  return raw/1.2f; // default measurement time register 69
}
void saveDaily() { if(prefsOK && daily.day) prefs.putBytes("daily",&daily,sizeof(daily)); }
void updateDLI(uint32_t nowMs, uint32_t epoch) {
  if(!epoch){ havePrev=false; return; }
  uint32_t day=localDay(epoch);
  if(daily.day!=day){ daily={day,0,0}; saveDaily(); }
  // Integrate trapezoids only across short, valid samples on the same calendar day.
  // Never extrapolate across power outages, bad readings, NTP jumps or midnight.
  if(havePrev && localDay(prevEpoch)==day && epoch>=prevEpoch && isfinite(prevLux) && isfinite(r.lux)){
    uint32_t ms=nowMs-prevMillis;
    double sec=ms/1000.0;
    if(ms<=2*SAMPLE_MS && ms>0 && fabs((double)(epoch-prevEpoch)-sec)<3){
      daily.luxSeconds+=(prevLux+r.lux)*0.5*sec;
      daily.validSeconds+=(uint32_t)(sec+0.5);
    }
  }
  havePrev=isfinite(r.lux); prevMillis=nowMs; prevEpoch=epoch; prevLux=r.lux;
}
bool initBus() {
  busReady = Wire.begin(SDA_PIN,SCL_PIN,100000);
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
void sample() {
  r=Reading{};
  if(!busReady) initBus();
  muxOK=busReady && mux.clear();
  if(muxOK){
    readChannelSHT(CH_IN,r.ti,r.hi);
    readChannelSHT(CH_OUT,r.to,r.ho);
    r.lux=readChannelLux();
  }
  r.vpd=r.dew=NAN;
  if(isfinite(r.ti)&&isfinite(r.hi)){
    r.vpd=saturation(r.ti)*(1-r.hi/100.0f);
    if(r.hi>0){ float g=logf(r.hi/100.0f)+17.27f*r.ti/(237.3f+r.ti); r.dew=237.3f*g/(17.27f-g); }
  }
  uint32_t now=millis(), epoch=epochNow(); lastCompleted=now; updateDLI(now,epoch);
  if(!count || now-lastHistory>=HISTORY_MS){
    history[head]={epoch,r.ti,r.hi,r.to,r.ho,r.lux,r.vpd,r.dew};
    head=(head+1)%HISTORY_CAP; if(count<HISTORY_CAP) count++; lastHistory=now;
  }
  if(now-lastSave>=SAVE_MS){ saveDaily(); lastSave=now; }
  Serial.printf("MUX %s | CH0 IN %.2f C %.2f %% | CH1 OUT %.2f C %.2f %% | CH2 Lux %.1f | VPD %.3f | DLI %.3f\n",muxOK?"OK":"ERR",r.ti,r.hi,r.to,r.ho,r.lux,r.vpd,epoch?daily.luxSeconds/target.factor/1e6:NAN);
}
void sendJSON(const String &s){ server.sendHeader("Cache-Control","no-store"); server.send(200,"application/json; charset=utf-8",s); }
void state() {
  uint32_t e=epochNow(); bool known=e&&daily.day==localDay(e);
  String s="{"; s.reserve(512);
  s+="\"ti\":"+jsonNum(r.ti)+",\"hi\":"+jsonNum(r.hi)+",\"to\":"+jsonNum(r.to)+",\"ho\":"+jsonNum(r.ho);
  s+=",\"lux\":"+jsonNum(r.lux,1)+",\"vpd\":"+jsonNum(r.vpd,3)+",\"dew\":"+jsonNum(r.dew);
  s+=",\"ppfd\":"+jsonNum(r.lux/target.factor,1)+",\"dli\":"+jsonNum(known?daily.luxSeconds/target.factor/1e6:NAN,3);
  s+=",\"coverage\":"+String(known?daily.validSeconds:0)+",\"epoch\":"+String(e)+",\"tz\":"+String(TZ_OFFSET);
  s+=",\"factor\":"+jsonNum(target.factor)+",\"targetDli\":"+jsonNum(target.dli)+",\"day\":"+jsonNum(target.day)+",\"night\":"+jsonNum(target.night)+",\"targetVpd\":"+jsonNum(target.vpd)+",\"hours\":"+jsonNum(target.hours);
  s+=",\"version\":\"V0.2.0\",\"mux\":"+String(muxOK?"true":"false");
  s+=",\"ageMs\":"+String(millis()-lastCompleted)+",\"sampleMs\":"+String(SAMPLE_MS);
  s+=",\"wifi\":"+String(WiFi.status()==WL_CONNECTED?"true":"false")+"}"; sendJSON(s);
}
bool parseFloatArg(const char *key,float lo,float hi,float &out){
  if(!server.hasArg(key)) return false;
  String s=server.arg(key); char *end=nullptr; float v=strtof(s.c_str(),&end);
  if(end==s.c_str()||*end!='\0'||!isfinite(v)||v<lo||v>hi) return false;
  out=v; return true;
}
void setTargets(){
  Targets t=target;
  if(!parseFloatArg("factor",10,300,t.factor)||!parseFloatArg("dli",.1,20,t.dli)||!parseFloatArg("day",15,35,t.day)||!parseFloatArg("night",10,35,t.night)||!parseFloatArg("vpd",.1,3,t.vpd)||!parseFloatArg("hours",1,23,t.hours)) {server.send(400,"text/plain","Invalid parameters");return;}
  target=t; if(prefsOK) prefs.putBytes("targets",&target,sizeof(target)); sendJSON("{\"ok\":true}");
}
void syncClock(){
  // Only bootstrap missing time. A valid NTP/device clock is not overwritten by visitors.
  if(epochNow()){sendJSON("{\"ok\":true}");return;}
  String s=server.arg("epoch"); char *end=nullptr; unsigned long v=strtoul(s.c_str(),&end,10);
  if(end==s.c_str()||*end||v<1704067200UL||v>=4102444800UL){server.send(400,"text/plain","Invalid time");return;}
  struct timeval tv={(time_t)v,0}; if(settimeofday(&tv,nullptr)!=0){server.send(500,"text/plain","Clock error");return;}
  havePrev=false; sendJSON("{\"ok\":true}");
}
void historyJSON(){
  server.setContentLength(CONTENT_LENGTH_UNKNOWN); server.send(200,"application/json"," "); server.sendContent("[");
  for(size_t i=0;i<count;i++){
    const Point &p=history[(head+HISTORY_CAP-count+i)%HISTORY_CAP];
    String s=i?",[":"[";
    s+=String(p.epoch)+","+jsonNum(p.ti)+","+jsonNum(p.hi)+","+jsonNum(p.to)+","+jsonNum(p.ho)+","+jsonNum(p.lux,1)+","+jsonNum(p.vpd,3)+","+jsonNum(p.dew)+"]"; server.sendContent(s);
  } server.sendContent("]");server.sendContent("");
}
void exportCSV(){
  server.sendHeader("Content-Disposition","attachment; filename=aroid_history.csv");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN); server.send(200,"text/csv; charset=utf-8","");
  server.sendContent("epoch_utc,inside_C,inside_RH_pct,outside_C,outside_RH_pct,lux,air_vpd_kPa,dew_C\r\n");
  for(size_t i=0;i<count;i++){
    const Point &p=history[(head+HISTORY_CAP-count+i)%HISTORY_CAP];
    String s=(p.epoch?String(p.epoch):String(""))+","+csvNum(p.ti)+","+csvNum(p.hi)+","+csvNum(p.to)+","+csvNum(p.ho)+","+csvNum(p.lux)+","+csvNum(p.vpd)+","+csvNum(p.dew)+"\r\n"; server.sendContent(s);
  } server.sendContent("");
}
bool ack(uint8_t address){ Wire.beginTransmission(address); return Wire.endTransmission()==0; }
void scanBus(){
  Serial.println("MVP-01: GPIO4 SDA, GPIO5 SCL, 100 kHz");
  if(!busReady || !mux.clear()){
    Serial.println("PCA9548A 0x70: not responding / bus fault"); return;
  }
  Serial.println("PCA9548A 0x70: OK");
  const uint8_t addresses[]={SHT_ADDR,SHT_ADDR,BH_ADDR};
  for(uint8_t ch=0;ch<3;ch++){
    bool found=mux.select(ch) && ack(addresses[ch]);
    Serial.printf("CH%u expected 0x%02X: %s\n",ch,addresses[ch],found?"ACK":"MISSING");
    if(!mux.clear()){Serial.println("MUX clear failed; check bus / power cycle");break;}
  }
}
void initAccessPoint(){
  if(prefsOK) apPassword=prefs.getString("apPass","");
  if(apPassword.length()!=16){
    char generated[17];
    snprintf(generated,sizeof(generated),"%08lX%08lX",(unsigned long)esp_random(),(unsigned long)esp_random());
    apPassword=generated;
    if(prefsOK) prefs.putString("apPass",apPassword);
  }
  if(WiFi.softAP(AP_SSID,apPassword.c_str())){
    Serial.printf("AP SSID: %s\nAP password (local only): %s\n",AP_SSID,apPassword.c_str());
    Serial.print("AP IP: ");Serial.println(WiFi.softAPIP());
  }else Serial.println("AP start failed");
}
void setup(){
  Serial.begin(115200); delay(400);
  initBus(); scanBus();
  prefsOK=prefs.begin("aroid02",false); // isolate historical V0.1.0 data
  if(prefsOK){
    if(prefs.getBytesLength("targets")==sizeof(target))prefs.getBytes("targets",&target,sizeof(target));
    if(!isfinite(target.factor)||target.factor<10||target.factor>300 || !isfinite(target.dli)||target.dli<.1f||target.dli>20 || !isfinite(target.day)||target.day<15||target.day>35 || !isfinite(target.night)||target.night<10||target.night>35 || !isfinite(target.vpd)||target.vpd<.1f||target.vpd>3 || !isfinite(target.hours)||target.hours<1||target.hours>23)target=Targets{};
    if(prefs.getBytesLength("daily")==sizeof(daily))prefs.getBytes("daily",&daily,sizeof(daily));
    if(!isfinite(daily.luxSeconds)||daily.luxSeconds<0)daily=Daily{};
  }
  WiFi.mode(strlen(WIFI_SSID)?WIFI_AP_STA:WIFI_AP); initAccessPoint();
  if(strlen(WIFI_SSID)){WiFi.begin(WIFI_SSID,WIFI_PASS);WiFi.setAutoReconnect(true);}
  server.on("/",HTTP_GET,[](){server.send_P(200,"text/html; charset=utf-8",PAGE);});
  server.on("/api/state",HTTP_GET,state);server.on("/api/history",HTTP_GET,historyJSON);
  server.on("/api/config",HTTP_POST,setTargets);server.on("/api/time",HTTP_POST,syncClock);
  server.on("/history.csv",HTTP_GET,exportCSV);server.begin();
  sample();lastSample=millis();
}
void loop(){
  server.handleClient();
  bool connected=WiFi.status()==WL_CONNECTED;
  if(connected&&!wifiWasConnected){Serial.print("LAN IP: ");Serial.println(WiFi.localIP());configTime(0,0,"pool.ntp.org","time.nist.gov");}
  wifiWasConnected=connected;
  uint32_t now=millis();if(now-lastSample>=SAMPLE_MS){lastSample=now;sample();}
  delay(2);
}
