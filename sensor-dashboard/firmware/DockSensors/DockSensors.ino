#include <Wire.h>

// UNO R4 WiFi Qwiic connector. PIM745 LSM6DS3TR-C through a TCA9548A.
TwoWire &bus = Wire1;
struct Sensor { uint8_t channel, address; bool ready; };
Sensor sensors[16];
uint8_t count = 0, muxAddress = 0;
uint32_t lastScan = 0, lastSample = 0, sequence = 0;

bool selectChannel(uint8_t mask) {
  bus.beginTransmission(muxAddress); bus.write(mask);
  return bus.endTransmission() == 0;
}
bool readBytes(uint8_t address, uint8_t reg, uint8_t *out, uint8_t n) {
  bus.beginTransmission(address); bus.write(reg);
  if (bus.endTransmission(false)) return false;
  if (bus.requestFrom(address, n) != n) { while (bus.available()) bus.read(); return false; }
  for (uint8_t i=0;i<n;i++) out[i]=bus.read();
  return true;
}
bool writeReg(uint8_t address, uint8_t reg, uint8_t value) {
  bus.beginTransmission(address); bus.write(reg); bus.write(value);
  return bus.endTransmission()==0;
}
bool configure(Sensor &s) {
  uint8_t id=0;
  if (!readBytes(s.address,0x0F,&id,1) || id!=0x6A) return false;
  // Block data update + register auto increment; 104Hz, +/-4g, +/-500deg/s.
  return writeReg(s.address,0x12,0x44) && writeReg(s.address,0x10,0x48) && writeReg(s.address,0x11,0x44);
}
void scan() {
  count=0; muxAddress=0;
  for (uint8_t a=0x70;a<=0x77;a++) {
    muxAddress=a;
    if (!selectChannel(0)) continue;
    if (bus.requestFrom(a,(uint8_t)1)!=1 || bus.read()!=0) continue;
    if (!selectChannel(1)) continue;
    if (bus.requestFrom(a,(uint8_t)1)!=1 || bus.read()!=1) continue;
    selectChannel(0); break;
  }
  if (muxAddress>0x77) muxAddress=0;
  // The loop leaves the last candidate assigned: verify it before using it.
  if (muxAddress) {
    if (!selectChannel(0) || bus.requestFrom(muxAddress,(uint8_t)1)!=1 || bus.read()!=0) muxAddress=0;
  }
  if (muxAddress) for(uint8_t c=0;c<8;c++) {
    if (!selectChannel(1<<c)) continue;
    for(uint8_t a=0x6A;a<=0x6B;a++) {
      Sensor s={c,a,false}; s.ready=configure(s);
      if(s.ready) sensors[count++]=s;
    }
  }
  if(muxAddress) selectChannel(0);
  Serial.print("{\"type\":\"status\",\"bus\":\"Qwiic\",\"mux\":"); Serial.print(muxAddress);
  Serial.print(",\"count\":");Serial.print(count);Serial.println("}");
  lastScan=millis();
}
int16_t signed16(uint8_t *b) { return (int16_t)((uint16_t)b[0] | ((uint16_t)b[1]<<8)); }
void setup() {
  Serial.begin(115200); bus.begin(); bus.setClock(400000); bus.setWireTimeout(20000,true);
  delay(1000); scan();
}
void loop() {
  if(millis()-lastScan>5000) scan();
  if(millis()-lastSample<20) return;
  lastSample=millis();
  Serial.print("{\"type\":\"sample\",\"seq\":");Serial.print(sequence++);
  Serial.print(",\"ms\":");Serial.print(lastSample);Serial.print(",\"sensors\":[");
  for(uint8_t i=0;i<count;i++) {
    Sensor &s=sensors[i]; uint8_t bytes[12];
    bool ok=selectChannel(1<<s.channel) && readBytes(s.address,0x22,bytes,12);
    if(i)Serial.print(',');
    Serial.print("{\"channel\":");Serial.print(s.channel);Serial.print(",\"address\":");Serial.print(s.address);
    Serial.print(",\"ok\":");Serial.print(ok?"true":"false");
    if(ok) {
      Serial.print(",\"a\":[");
      for(uint8_t k=0;k<3;k++){if(k)Serial.print(',');Serial.print(signed16(bytes+6+2*k)*0.000122f*9.80665f,5);}
      Serial.print("],\"g\":[");
      for(uint8_t k=0;k<3;k++){if(k)Serial.print(',');Serial.print(signed16(bytes+2*k)*0.0175f,4);}
      Serial.print(']');
    }
    Serial.print('}');
  }
  Serial.println("]}");
  if(muxAddress)selectChannel(0);
}
