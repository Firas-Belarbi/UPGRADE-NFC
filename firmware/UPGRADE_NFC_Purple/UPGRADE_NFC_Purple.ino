/*
  UPGRADE NFC v3 - purple UI + persistent storage-first NFC lab.
  Hardware: ESP32-WROOM-32; ST7735S 128x160; PN532 SPI; joystick.
  WARNING: CLONE is NDEF data copying to YOUR blank test tags, not RF cloning.
  EMULATE is experimental Type 4 NDEF-only target mode (never card UID/keys).
  DO NOT use write/clone/erase on student/bank/access/transport cards.
  Pins: TFT CS26 DC25 RST33, PN532 CS27, joystick X34 Y35 SW32,
        common SPI SCK18 MISO19 MOSI23.
*/
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_PN532.h>
#include <Preferences.h>
#include <math.h>
#include <string.h>
#include <stddef.h>

#define TFT_CS 26
#define TFT_DC 25
#define TFT_RST 33
#define PN532_CS 27
#define JX 34
#define JY 35
#define JB 32

// NDEF message is limited to 96 bytes so it fits in two Classic NFC sectors.
#define MAX_VALUE_BYTES 78
#define NDEF_CAP 96
#define MAX_RECORDS 6
#define MAGIC_RECORD 0x4F4D4E32UL

const char *DEMO_URL = "https://example.com/";
uint8_t KEY_DEFAULT[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
uint8_t KEY_MAD[6] = {0xA0,0xA1,0xA2,0xA3,0xA4,0xA5};
uint8_t KEY_NDEF[6] = {0xD3,0xF7,0xD3,0xF7,0xD3,0xF7};

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
Adafruit_PN532 nfc(PN532_CS, &SPI);
Preferences prefs;

// Black and neon-purple theme.
const uint16_t C_BG = 0x0801;
const uint16_t C_PURPLE = 0xB81F;
const uint16_t C_DEEP = 0x400C;
const uint16_t C_PINK = 0xECDF;
const uint16_t C_CYAN = 0xDCDF;
const uint16_t C_WHITE = 0xFFFF;
const uint16_t C_GRAY = 0xB4D8;
const uint16_t C_GREEN = 0x5770;
const uint16_t C_RED = 0xFA4B;
const uint16_t C_PANEL = 0x1044;
const uint16_t C_ACCENT = 0x981D;

// Menus are English because the default GFX font cannot shape Arabic.
enum Menu { M_SCAN, M_COPY, M_WRITE, M_STORAGE, M_CLONE, M_EMULATE, M_VERIFY, M_ERASE, M_COUNT };
const char *MENU_NAMES[] = {"SCAN", "COPY", "WRITE", "STORAGE", "CLONE", "EMULATE", "VERIFY", "ERASE"};
enum Kind : uint8_t { KIND_NONE, KIND_URL, KIND_TEXT };
enum Family : uint8_t { F_UNKNOWN, F_CLASSIC_DEFAULT, F_CLASSIC_NDEF, F_NTAG };
enum Event { EV_NONE, EV_LEFT, EV_RIGHT, EV_UP, EV_DOWN, EV_CLICK, EV_HOLD };

struct Tag {
  uint8_t uid[10];
  uint8_t len;
  char hex[21];
  Family family;
};

struct Record {
  uint32_t magic;
  char uid[21];
  uint8_t uidLen;
  uint8_t family;
  uint8_t kind;
  char value[MAX_VALUE_BYTES + 1];
  uint8_t data[64][16]; // diagnostic snapshot, NEVER written to another tag
  uint8_t valid[8];     // one bit per successfully read data block
  uint8_t blocksRead;
  uint32_t hash;
};

Record working;
String draftText = DEMO_URL;
Kind draftKind = KIND_URL;
uint8_t menuPos = 0;
uint8_t savedCount = 0;
uint8_t savedPos = 0;
uint8_t activeSlot = 0; // All CLONE/EMULATE/VERIFY actions load this record from NVS.
float wheelPhase = 0;
const uint8_t MAX_OWNED = 8;
// Only NDEF demo cards written by this firmware can be erased/re-written.
// Public release: legacy URL-only ownership recognition is disabled.


// --------------------------------------------------------------------
// Joystick: move once for each displacement; button action on release.
// Hold button >=850 ms to cancel/go back. No delays in input scanning.
// --------------------------------------------------------------------
Event joy() {
  static bool axisLatched = false, previousDown = false;
  static unsigned long pressedAt = 0, lastEvent = 0;
  bool down = digitalRead(JB) == LOW;
  Event e = EV_NONE;
  if (down && !previousDown) pressedAt = millis();
  if (!down && previousDown) e = (millis() - pressedAt >= 850) ? EV_HOLD : EV_CLICK;
  previousDown = down;
  if (e != EV_NONE) { lastEvent = millis(); return e; }
  if (down) return EV_NONE;
  int x = analogRead(JX), y = analogRead(JY);
  int dx = x - 2048, dy = y - 2048;
  if (abs(dx) < 420 && abs(dy) < 420) { axisLatched = false; return EV_NONE; }
  if (axisLatched || millis() - lastEvent < 160) return EV_NONE;
  if (abs(dx) > abs(dy) && abs(dx) > 800) e = dx > 0 ? EV_RIGHT : EV_LEFT;
  else if (abs(dy) > 800) e = dy > 0 ? EV_DOWN : EV_UP;
  if (e != EV_NONE) { axisLatched = true; lastEvent = millis(); }
  return e;
}

void setText(uint8_t size, uint16_t color, int x, int y) {
  tft.setTextColor(color);
  tft.setTextSize(size);
  tft.setCursor(x, y);
}
void background() {
  tft.fillScreen(C_BG);
  // Angular purple corner brackets from UPGRADE's original dashboard.
  for (int i=0; i<2; ++i) {
    int x = i ? 125 : 2;
    int dir = i ? -1 : 1;
    tft.drawFastVLine(x,2,35,C_ACCENT);
    tft.drawFastVLine(x,122,36,C_ACCENT);
    tft.drawLine(x,2,x+dir*34,2,C_PURPLE);
    tft.drawLine(x,157,x+dir*34,157,C_PURPLE);
    tft.drawLine(x,45,x+dir*13,29,C_DEEP);
    tft.drawLine(x,115,x+dir*13,130,C_DEEP);
  }
  tft.drawFastHLine(7,19,114,C_DEEP);
  tft.drawFastHLine(7,136,114,C_DEEP);
}
void header(const char* title) {
  background();
  setText(1,C_CYAN,5,7); tft.print(title);
  tft.fillCircle(119,11,3,C_GREEN);
}
void footer(const char* a, const char* b) {
  tft.fillRect(4,139,120,17,C_BG);
  setText(1,C_GRAY,6,140); tft.print(a);
  setText(1,C_CYAN,6,150); tft.print(b);
}
void drawShort(const String &s, int y, int limit = 19, uint16_t color = C_CYAN) {
  String v=s;
  if ((int)v.length()>limit) v=v.substring(0,limit);
  setText(1,color,5,y);tft.print(v);
}
void lines(const String& s, int y, int widthChars = 19, int maxLines = 4) {
  String ascii=s;
  for (unsigned int i=0;i<ascii.length();++i) if ((uint8_t)ascii[i]>127) ascii.setCharAt(i,'?');
  for (int i=0;i<maxLines && i*widthChars<(int)ascii.length();++i)
    drawShort(ascii.substring(i*widthChars,(i+1)*widthChars),y+i*11,widthChars,C_CYAN);
}

void waitDismiss() {
  footer("LEFT : back", "PRESS/HOLD : back");
  while (true) {
    Event e = joy();
    if (e == EV_CLICK || e == EV_HOLD || e == EV_LEFT) return;
    delay(12);
  }
}
void resultScreen(const char* title, const String& message, const String& detail = "", bool ok = true) {
  header(title);
  tft.drawCircle(64, 49, 23, ok ? C_CYAN : C_RED);
  tft.drawCircle(64, 49, 19, ok ? C_PURPLE : C_DEEP);
  if (ok) {
    tft.drawLine(51, 49, 60, 59, C_GREEN);
    tft.drawLine(60, 59, 79, 35, C_GREEN);
  } else {
    tft.drawLine(53, 40, 75, 60, C_RED);
    tft.drawLine(75, 40, 53, 60, C_RED);
  }
  drawShort(message, 80);
  lines(detail, 95, 19, 3);
  Serial.print(title); Serial.print(": "); Serial.println(message);
  if (detail.length()) Serial.println(detail);
  waitDismiss();
}

// Neon iconography.
void holoIcon(int mode,int cx=64,int cy=76) {
  uint16_t metal=C_CYAN;
  if (mode==M_SCAN) {
    for (int r=8;r<=23;r+=7)tft.drawCircle(cx,cy,r,(r==23)?C_GRAY:metal);
    tft.drawLine(cx,cy,cx+17,cy-14,C_GREEN);tft.fillCircle(cx,cy,3,C_WHITE);
  } else if(mode==M_COPY || mode==M_CLONE) {
    tft.drawRoundRect(cx-23,cy-17,35,24,3,C_GRAY);
    tft.drawRoundRect(cx-13,cy-8,35,24,3,metal);
    tft.drawFastHLine(cx-7,cy,21,C_WHITE);
    if(mode==M_CLONE){
      tft.drawLine(cx-4,cy+21,cx+14,cy+21,metal);
      tft.fillTriangle(cx+14,cy+17,cx+14,cy+25,cx+21,cy+21,metal);
    }
  } else if(mode==M_WRITE){
    tft.drawRoundRect(cx-21,cy-11,42,24,3,C_GRAY);
    tft.drawLine(cx-14,cy+7,cx+13,cy-19,metal);
    tft.drawLine(cx-12,cy+10,cx+15,cy-16,C_WHITE);
  } else if(mode==M_STORAGE){
    for(int i=0;i<3;i++){
      tft.drawRoundRect(cx-22,cy-21+i*14,44,12,2,i==1?C_WHITE:C_GRAY);
      tft.fillCircle(cx+15,cy-15+i*14,2,metal);
    }
  } else if(mode==M_EMULATE){
    tft.fillCircle(cx,cy,3,C_WHITE);
    tft.drawCircle(cx,cy,10,metal);
    tft.drawCircle(cx,cy,19,C_GRAY);
    for(int a=210;a<=330;a+=10){
      float x=a*6.28318530718f/360.0f;
      tft.drawPixel(cx+(int)(26*cos(x)),cy+(int)(26*sin(x)),C_WHITE);
    }
  } else if(mode==M_VERIFY){
    tft.drawCircle(cx,cy,24,C_GRAY);
    tft.drawLine(cx-14,cy,cx-2,cy+12,C_GREEN);
    tft.drawLine(cx-2,cy+12,cx+19,cy-12,C_WHITE);
  } else if(mode==M_ERASE){
    tft.drawRoundRect(cx-18,cy-18,36,36,4,C_GRAY);
    tft.drawLine(cx-11,cy-11,cx+11,cy+11,C_RED);
    tft.drawLine(cx+11,cy-11,cx-11,cy+11,C_RED);
  }
}
const float TAU=6.28318530718f;
void bootScreen() {
  for(int f=0;f<16;f++){
    background();
    tft.drawCircle(64,75,22+f, f&1?C_DEEP:C_PURPLE);
    tft.drawCircle(64,75,18,C_CYAN);
    tft.fillCircle(64,75,6,C_PANEL);
    setText(2,C_WHITE,16,59);tft.print("UPGRADE");
    setText(1,C_GRAY,31,91);tft.print("NFC TOOL");
    delay(27);
  }
}
void wheelFrame(float angle,uint8_t selected) {
  tft.fillScreen(C_BG);
  for(int i=0;i<2;i++) {
    int x=i?125:2, d=i?-1:1;
    tft.drawFastVLine(x,2,33,C_PURPLE);
    tft.drawFastVLine(x,123,35,C_PURPLE);
    tft.drawFastHLine(i?84:2,2,42,C_PURPLE);
    tft.drawFastHLine(i?84:2,157,42,C_PURPLE);
    tft.drawLine(x,42,x+d*5,37,C_DEEP);
    tft.drawLine(x,119,x+d*5,114,C_DEEP);
  }
  setText(1,C_WHITE,43,7); tft.print("UPGRADE");
  setText(1,C_PURPLE,37,19); tft.print("NFC / LAB");
  tft.drawFastHLine(22,30,84,C_DEEP);
  const int cx=64,cy=73;
  tft.drawCircle(cx,cy,34,C_DEEP);
  tft.drawCircle(cx,cy,31,C_PURPLE);
  tft.drawCircle(cx,cy,29,C_DEEP);
  for(int i=0;i<24;i++) {
    float a=angle+i*TAU/24;
    tft.drawLine(cx+(int)(34*sin(a)),cy-(int)(34*cos(a)),
                 cx+(int)(37*sin(a)),cy-(int)(37*cos(a)),C_DEEP);
  }
  holoIcon(selected,cx,cy);
  setText(2,C_WHITE,64-(int)strlen(MENU_NAMES[selected])*6,115);
  tft.print(MENU_NAMES[selected]);
  const char* subtitles[]={"FIND NEARBY TAG","READ + SAVE","WRITE NDEF","SAVED RECORDS","COPY SAVED NDEF","NDEF DEMO","CHECK DATA","CLEAR OWN NDEF"};
  setText(1,C_CYAN,64-(int)strlen(subtitles[selected])*3,134);
  tft.print(subtitles[selected]);
  for(int i=0;i<M_COUNT;i++) tft.fillCircle(29+i*10,150,2,i==selected?C_PURPLE:C_DEEP);
}
void drawWheel(){wheelFrame(wheelPhase,menuPos);}
void spinWheel(int direction){
  uint8_t before=menuPos;
  uint8_t after=(menuPos+M_COUNT+direction)%M_COUNT;
  float step=TAU/M_COUNT;
  // Keep the existing menu animation and navigation.
  for(int frame=1;frame<=3;frame++){
    wheelFrame(wheelPhase+direction*step*(frame/3.0f),frame<2?before:after);
    delay(20);
  }
  wheelPhase+=direction*step;
  menuPos=after;
}

// --------------------------------------------------------------------
// NFC / NDEF
// --------------------------------------------------------------------
void hexUid(const uint8_t *uid, uint8_t len, char *out) {
  const char* digits = "0123456789ABCDEF";
  uint8_t n = len > 10 ? 10 : len;
  for (uint8_t i=0; i<n; i++) {
    out[i*2]=digits[uid[i]>>4];
    out[i*2+1]=digits[uid[i]&0x0F];
  }
  out[n*2]='\0';
}
bool sameTag(const Tag& a, const Tag& b) {
  return a.len==b.len && memcmp(a.uid,b.uid,a.len)==0;
}
bool pollTag(Tag &t, uint16_t timeout=250) {
  memset(&t,0,sizeof(t));
  digitalWrite(TFT_CS, HIGH);
  if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A,t.uid,&t.len,timeout)) return false;
  if (t.len==0 || t.len>7) return false;
  hexUid(t.uid,t.len,t.hex);
  return true;
}
bool reselect(const Tag& want) {
  Tag fresh;
  return pollTag(fresh,650) && sameTag(fresh,want);
}

bool authKey(const Tag& t, uint8_t sector, uint8_t *key) {
  return nfc.mifareclassic_AuthenticateBlock((uint8_t*)t.uid,t.len,sector*4,0,key)!=0;
}
Family familyOf(const Tag& tag) {
  // 7-byte tags are often Type 2; use the CC rather than UID length alone.
  if (tag.len==7) {
    uint8_t cc[4];
    if (nfc.ntag2xx_ReadPage(3,cc) && cc[0]==0xE1 && cc[2]>0) return F_NTAG;
    if (!reselect(tag)) return F_UNKNOWN;
  }
  // Deliberately only test the public, documented keys, not a key dictionary.
  if (authKey(tag,0,KEY_DEFAULT)) return F_CLASSIC_DEFAULT;
  if (!reselect(tag)) return F_UNKNOWN;
  if (authKey(tag,0,KEY_MAD)) return F_CLASSIC_NDEF;
  return F_UNKNOWN;
}

// CRC-8/MIFARE-MAD: poly=0x1D, init=0xC7, non-reflected.
uint8_t madCRC(const uint8_t* data, size_t count) {
  uint8_t crc=0xC7;
  for (size_t i=0;i<count;i++) {
    crc ^= data[i];
    for (uint8_t b=0;b<8;b++) crc=(crc&0x80) ? (uint8_t)((crc<<1)^0x1D) : (uint8_t)(crc<<1);
  }
  return crc;
}

// Output includes NDEF TLV (03 len ... FE), not merely the record bytes.
// One short NDEF URI or UTF-8 text record, up to 96 bytes total.
bool encodeNdef(Kind kind, const String& value, uint8_t out[NDEF_CAP], uint8_t &written) {
  memset(out,0,NDEF_CAP);
  written=0;
  if ((kind!=KIND_URL && kind!=KIND_TEXT) || value.length()==0 || value.length()>MAX_VALUE_BYTES) return false;
  const uint8_t vlen=(uint8_t)value.length();
  const uint8_t payloadLen=(kind==KIND_URL)?vlen+1:vlen+3;
  const uint8_t ndefLen=4+payloadLen;
  uint16_t total=2+ndefLen+1;
  if (total>NDEF_CAP) return false;
  int n=0;
  out[n++]=0x03; out[n++]=ndefLen;
  out[n++]=0xD1; // MB, ME, SR, TNF Well-Known
  out[n++]=0x01; out[n++]=payloadLen;
  out[n++]=(kind==KIND_URL)?'U':'T';
  if (kind==KIND_URL) out[n++]=0x00; // no prefix; complete URL follows
  else {
    bool nonAscii=false;
    for (size_t i=0;i<value.length();i++) if ((uint8_t)value[i]>127) nonAscii=true;
    out[n++]=0x02;
    out[n++]=nonAscii?'a':'e'; out[n++]=nonAscii?'r':'n';
  } // UTF-8 text, use ar for non-ASCII, en otherwise
  memcpy(out+n,value.c_str(),vlen);
  n+=vlen;
  out[n++]=0xFE;
  written=n;
  return (unsigned)n==total;
}

bool decodeNdef(const uint8_t *raw, size_t n, Kind& kind, String &value) {
  kind=KIND_NONE; value="";
  size_t pos=0;
  while (pos<n) {
    uint8_t tlv=raw[pos++];
    if (tlv==0x00) continue;
    if (tlv==0xFE) break;
    if (pos>=n) return false;
    uint16_t length=raw[pos++];
    if (length==0xFF) {
      if (pos+2>n) return false;
      length=((uint16_t)raw[pos]<<8)|raw[pos+1]; pos+=2;
    }
    if (pos+length>n) return false;
    if (tlv!=0x03) { pos+=length; continue; }
    // Single well-known short record. Do not pretend other NDEF formats were decoded.
    if (length<5 || raw[pos]!=0xD1 || raw[pos+1]!=1) return false;
    uint8_t pLen=raw[pos+2], type=raw[pos+3];
    if ((size_t)4+pLen>length) return false;
    size_t v=pos+4;
    if (type=='U' && pLen>=1) {
      const char *pre="";
      switch (raw[v]) {
        case 1: pre="http://www."; break;
        case 2: pre="https://www."; break;
        case 3: pre="http://"; break;
        case 4: pre="https://"; break;
        case 0: break;
        default: return false;
      }
      value=pre;
      for (uint8_t i=1;i<pLen;i++) value+=(char)raw[v+i];
      kind=KIND_URL;
    } else if (type=='T' && pLen>=1) {
      uint8_t langLen=raw[v]&0x3F;
      bool utf16=(raw[v]&0x80)!=0;
      if (utf16 || langLen+1>pLen) return false;
      for (uint8_t i=langLen+1;i<pLen;i++) value+=(char)raw[v+i];
      kind=KIND_TEXT;
    } else return false;
    if (value.length()>MAX_VALUE_BYTES) { kind=KIND_NONE; value=""; return false; }
    return true;
  }
  return false;
}

bool readClassicNdef(const Tag& tag, Kind &kind, String &value) {
  uint8_t buf[NDEF_CAP]={0};
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(tag)) return false;
    uint8_t* key=(tag.family==F_CLASSIC_NDEF)?KEY_NDEF:KEY_DEFAULT;
    if (!authKey(tag,s,key)) return false;
    for (uint8_t offset=0;offset<3;offset++) {
      if (!nfc.mifareclassic_ReadDataBlock(s*4+offset,buf+(s-1)*48+offset*16)) return false;
    }
  }
  return decodeNdef(buf,NDEF_CAP,kind,value);
}
bool readNtagNdef(const Tag &tag, Kind &kind, String &value) {
  if (!reselect(tag)) return false;
  uint8_t cc[4];
  if (!nfc.ntag2xx_ReadPage(3,cc) || cc[0]!=0xE1 || cc[2]==0) return false;
  uint16_t cap=cc[2]*8U;
  if (cap>NDEF_CAP) cap=NDEF_CAP;
  uint8_t buf[NDEF_CAP]={0};
  for (uint8_t p=4;p<4+(cap+3)/4;p++) {
    if (!nfc.ntag2xx_ReadPage(p,buf+(p-4)*4)) return false;
  }
  return decodeNdef(buf,cap,kind,value);
}

uint32_t hashRecord(const Record &r) {
  const uint8_t *bytes=(const uint8_t*)&r;
  uint32_t hash=2166136261UL;
  for (size_t i=0;i<offsetof(Record, hash);i++) hash=(hash^bytes[i])*16777619UL;
  return hash;
}
void setValid(Record& r, int b) {
  uint8_t flag=(uint8_t)(1<<(b&7));
  if (!(r.valid[b>>3]&flag)) { r.valid[b>>3]|=flag; r.blocksRead++; }
}
bool getValid(const Record& r, int b) { return (r.valid[b>>3]&(1<<(b&7)))!=0; }
void scanClassic(const Tag &tag, Record &r) {
  uint8_t sectorsAuthenticated=0, denied=0, failedBlocks=0;
  for (uint8_t s=0;s<16;s++) {
    // Two documented public keys only. This does not defeat private keys.
    if (!reselect(tag)) {
      Serial.println("SCAN STOP: tag removed or changed");
      break;
    }
    bool publicOk=authKey(tag,s,KEY_DEFAULT);
    const char* keyName="factory";
    if (!publicOk) {
      // Recover the card state after a failed key before trying again.
      if (!reselect(tag)) {Serial.println("SCAN STOP: tag lost");break;}
      publicOk=authKey(tag,s,(s==0)?KEY_MAD:KEY_NDEF);
      keyName=(s==0)?"MAD public":"NDEF public";
    }
    if (!publicOk) {
      denied++;
      Serial.printf("Sector %02u: unavailable (key/access/communication)\n",s);
      continue;
    }
    sectorsAuthenticated++;
    uint8_t thisSector=0;
    for (uint8_t offset=0;offset<3;offset++) {
      uint8_t b=s*4+offset;
      if (nfc.mifareclassic_ReadDataBlock(b,r.data[b])) {
        setValid(r,b);thisSector++;
      } else {
        failedBlocks++;
        Serial.printf("  Block %u: READ FAILED\n",b);
      }
    }
    Serial.printf("Sector %02u: public auth (%s), blocks %u/3\n",s,keyName,thisSector);
  }
  Serial.printf("SCAN SUMMARY: auth sectors=%u/16, unavailable=%u, read errors=%u, data blocks=%u/48\n",
                sectorsAuthenticated,denied,failedBlocks,r.blocksRead);
  // Decode the actual bytes read: never interpret uninitialized/missing data.
  if (getValid(r,4)&&getValid(r,5)&&getValid(r,6)&&
      getValid(r,8)&&getValid(r,9)&&getValid(r,10)) {
    uint8_t buf[96];
    for (int i=0;i<3;i++) {
      memcpy(buf+i*16,r.data[4+i],16);
      memcpy(buf+48+i*16,r.data[8+i],16);
    }
    Kind k=KIND_NONE; String v;
    if (decodeNdef(buf,96,k,v)) {
      r.kind=k;
      strncpy(r.value,v.c_str(),MAX_VALUE_BYTES);
      r.value[MAX_VALUE_BYTES]=0;
    }
  }
}

// --------------------------------------------------------------------
// Flash records. Each record is verified and count is committed LAST.
// --------------------------------------------------------------------
bool loadRecord(uint8_t slot, Record &r) {
  if (slot>=MAX_RECORDS) return false;
  char key[16]; snprintf(key,sizeof(key),"r%u",slot);
  if (prefs.getBytesLength(key)!=sizeof(Record)) return false;
  if (prefs.getBytes(key,&r,sizeof(Record))!=sizeof(Record)) return false;
  if (r.magic!=MAGIC_RECORD || r.hash!=hashRecord(r)) return false;
  if (!memchr(r.uid,0,sizeof(r.uid)) || !memchr(r.value,0,sizeof(r.value))) return false;
  return true;
}
int findRecord(const char *uid) {
  static Record test;
  for (uint8_t i=0;i<savedCount;i++) if (loadRecord(i,test) && strcmp(test.uid,uid)==0) return i;
  return -1;
}
bool storeRecord(Record &r, bool mergeOld=true, bool activate=true) {
  int slot=findRecord(r.uid);
  bool isNew=slot<0;
  if (isNew) {
    if (savedCount>=MAX_RECORDS) return false;
    slot=savedCount;
  } else {
    static Record old;
    if (mergeOld && loadRecord(slot,old)) {
      for (int b=0;b<64;b++) {
        if (!getValid(r,b) && getValid(old,b)) {
          memcpy(r.data[b],old.data[b],16); setValid(r,b);
        }
      }
      if (r.kind==KIND_NONE && old.kind!=KIND_NONE) {
        r.kind=old.kind; strncpy(r.value,old.value,sizeof(r.value));
      }
    }
  }
  r.hash=hashRecord(r);
  char key[16]; snprintf(key,sizeof(key),"r%u",(unsigned)slot);
  if (prefs.putBytes(key,&r,sizeof(Record))!=sizeof(Record)) return false;
  static Record check;
  if (!loadRecord(slot,check) || check.hash!=r.hash) return false;
  if (isNew) {
    savedCount++;
    if (prefs.putUChar("count",savedCount)!=1) return false;
  }
  if (activate) {
    savedPos=slot;
    activeSlot=slot;
    prefs.putUChar("active",activeSlot);
  }
  return true;
}
bool selectActive(uint8_t slot) {
  static Record r;
  if (slot>=savedCount || !loadRecord(slot,r)) return false;
  activeSlot=slot;
  savedPos=slot;
  prefs.putUChar("active",slot);
  Serial.printf("STORAGE SOURCE selected=%u UID=%s blocks=%u NDEF=%d\n",
                slot,r.uid,r.blocksRead,r.kind);
  return true;
}
bool activeRecord(Record& out) {
  return activeSlot<savedCount && loadRecord(activeSlot,out);
}
// Save only the just-written/verified demo NDEF; no stale block merge.
bool archiveWritten(const Tag& t, Kind kind,const String &value, bool activate=true) {
  Record r={};
  r.magic=MAGIC_RECORD;
  strncpy(r.uid,t.hex,sizeof(r.uid)-1);
  r.uidLen=t.len;
  r.family=t.family;
  r.kind=kind;
  strncpy(r.value,value.c_str(),MAX_VALUE_BYTES);
  return storeRecord(r,false,activate);
}
void printRecord(const Record &r) {
  Serial.println("\n======= CAPTURE =======");
  Serial.print("UID: "); Serial.println(r.uid);
  Serial.print("Family: "); Serial.println(r.family==F_CLASSIC_DEFAULT?"Classic/default":
    r.family==F_CLASSIC_NDEF?"Classic/NDEF":r.family==F_NTAG?"NTAG":"Unknown / UID only");
  Serial.printf("Readable blocks: %u / 48 (trailer blocks excluded)\n",r.blocksRead);
  for (uint8_t b=0;b<64;b++) if (getValid(r,b)) {
    Serial.printf("Block %02u: ",b);
    for (int i=0;i<16;i++) Serial.printf("%02X",r.data[b][i]);
    Serial.println();
  }
  Serial.print("NDEF: ");
  if (r.kind!=KIND_NONE) Serial.println(r.value);
  else Serial.println("not available / not decoded");
  Serial.println("=======================");
}

bool waitForCard(Tag& tag, const char* title, const char* instruction) {
  header(title);
  setText(1,C_WHITE,6,35); tft.print(instruction);
  tft.drawCircle(64,88,30,C_PURPLE);
  tft.drawCircle(64,88,17,C_DEEP);
  tft.fillCircle(64,88,5,C_CYAN);
  footer("PLACE TAG ON READER", "HOLD / LEFT : cancel");
  Serial.println(instruction);
  while (true) {
    Event e=joy();
    if (e==EV_HOLD || e==EV_LEFT) return false;
    if (pollTag(tag,250)) {
      Serial.print("TAG UID: "); Serial.println(tag.hex);
      return true;
    }
    delay(15);
  }
}

// --------------------------------------------------------------------
// SCAN & COPY are read-only on all cards.
// --------------------------------------------------------------------
void doScan(bool save) {
  Tag t;
  if (!waitForCard(t,save?"COPY / SAVE":"SCAN / READ","Present your NFC tag")) return;
  t.family=familyOf(t);
  memset(&working,0,sizeof(working));
  working.magic=MAGIC_RECORD;
  strncpy(working.uid,t.hex,sizeof(working.uid)-1);
  working.uidLen=t.len;
  working.family=t.family;
  if (t.family==F_CLASSIC_DEFAULT || t.family==F_CLASSIC_NDEF) {
    header(save?"CAPTURING":"READING");
    drawShort("Classic sectors 0..15",42);
    footer("Keep card on PN532", "Read only");
    scanClassic(t,working);
  } else if (t.family==F_NTAG) {
    Kind k=KIND_NONE; String v;
    if (readNtagNdef(t,k,v)) {
      working.kind=k;
      strncpy(working.value,v.c_str(),MAX_VALUE_BYTES);
    }
  }
  printRecord(working);
  Serial.println("NOTE: UID alone is not a service/app card number or clone.");
  // Keep fresh detection separate from older archive entries.
  Kind freshlyReadKind=(Kind)working.kind;
  String freshlyReadValue=working.value;
  bool stored=true;
  if (save) {
    stored=storeRecord(working);
  }
  header(save?"COPY RESULT":"SCAN RESULT");
  drawShort(String("UID: ")+t.hex,30,19,C_WHITE);
  drawShort(String("Blocks: ")+String(working.blocksRead)+" / 48",46);
  drawShort(String("Type: ")+(t.family==F_NTAG?"Type2":
    t.family==F_UNKNOWN?"UID only":"Classic"),60);
  if (freshlyReadKind!=KIND_NONE) {
    drawShort("NDEF:",78,19,C_GREEN);
    lines(freshlyReadValue,90,19,3);
  } else drawShort("No decoded NDEF",85,19,C_GRAY);
  if (save) drawShort(stored?"SAVED TO ESP32":"SAVE FAILED",125,19,stored?C_GREEN:C_RED);
  waitDismiss();
}

// --------------------------------------------------------------------
// WRITING: ONLY verified empty NFC lab tags; no arbitrary block copying.
// Classic NDEF spans sectors 1 & 2 (96 bytes); MAD uses CRC-8/MIFARE-MAD.
// Physical card must remain motionless for entire operation.
// --------------------------------------------------------------------
// Own/demo card registry: the firmware may only erase NDEF payloads that
// it wrote itself. The public build does not trust a URL as proof of ownership.
bool isOwned(const char *uid) {
  uint8_t count=prefs.getUChar("ownN",0);
  if (count>MAX_OWNED) count=MAX_OWNED;
  for (uint8_t i=0;i<count;i++) {
    char key[12]; snprintf(key,sizeof(key),"own%u",i);
    if (prefs.getString(key,"")==String(uid)) return true;
  }
  return false;
}
bool markOwned(const char* uid) {
  if (isOwned(uid)) return true;
  uint8_t n=prefs.getUChar("ownN",0);
  if (n>=MAX_OWNED) return false;
  char key[12];snprintf(key,sizeof(key),"own%u",n);
  if (!prefs.putString(key,String(uid))) return false;
  return prefs.putUChar("ownN",n+1)==1;
}
bool legacyDemoAuthorized(Kind kind,const String& text) {
  (void)kind; (void)text;
  return false; // Public build: a shared demo URL is not proof of ownership.
}

bool zero16(const uint8_t b[16]) {
  for (int i=0;i<16;i++) if (b[i]!=0) return false;
  return true;
}
bool checkEmptyClassic(const Tag& t) {
  if (t.family!=F_CLASSIC_DEFAULT || !reselect(t)) return false;
  if (!authKey(t,0,KEY_DEFAULT)) return false;
  uint8_t b[16];
  if (!nfc.mifareclassic_ReadDataBlock(1,b) || !zero16(b)) return false;
  if (!nfc.mifareclassic_ReadDataBlock(2,b) || !zero16(b)) return false;
  if (!nfc.mifareclassic_ReadDataBlock(3,b)) return false;
  if (b[6]!=0xFF || b[7]!=0x07 || b[8]!=0x80 || b[9]!=0x69) return false;
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_DEFAULT)) return false;
    for (uint8_t off=0;off<3;off++) {
      if (!nfc.mifareclassic_ReadDataBlock(s*4+off,b) || !zero16(b)) return false;
    }
    if (!nfc.mifareclassic_ReadDataBlock(s*4+3,b)) return false;
    if (b[6]!=0xFF || b[7]!=0x07 || b[8]!=0x80 || b[9]!=0x69) return false;
  }
  return true;
}
bool checkEmptyNtag(const Tag& t, size_t ndefLen) {
  if (t.family!=F_NTAG || !reselect(t)) return false;
  uint8_t cc[4];
  if (!nfc.ntag2xx_ReadPage(3,cc) || cc[0]!=0xE1 || cc[2]==0) return false;
  if ((cc[3]&0x0F)!=0 || ndefLen>cc[2]*8U) return false;
  uint8_t first[4];
  if (!nfc.ntag2xx_ReadPage(4,first)) return false;
  bool zero=true;
  for (int i=0;i<4;i++) if (first[i]) zero=false;
  bool emptyNdef=(first[0]==0x03 && first[1]==0x00 && first[2]==0xFE && first[3]==0);
  if (!(zero || emptyNdef)) return false;
  // A blank header alone is insufficient: check all pages to be overwritten.
  for (size_t p=5;p<4+(ndefLen+3)/4;p++) {
    uint8_t bytes[4];
    if (!nfc.ntag2xx_ReadPage((uint8_t)p,bytes)) return false;
    for (uint8_t j=0;j<4;j++) if (bytes[j]!=0) return false;
  }
  return true;
}

bool writeClassicEmpty(const Tag& t,const uint8_t raw[NDEF_CAP]) {
  // Stage 1: data only; verify before changing the public sector keys.
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_DEFAULT)) return false;
    for (uint8_t off=0;off<3;off++) {
      uint8_t b=s*4+off;
      uint8_t *data=(uint8_t*)(raw+(s-1)*48+off*16);
      if (!nfc.mifareclassic_WriteDataBlock(b,data)) return false;
      uint8_t check[16];
      if (!nfc.mifareclassic_ReadDataBlock(b,check) || memcmp(check,data,16)!=0) return false;
    }
  }
  // Stage 2: MAD1 only advertises sectors 1 and 2 as NFC (AID E103).
  uint8_t mad[32]={0};
  mad[1]=0x01;
  mad[2]=0x03; mad[3]=0xE1;
  mad[4]=0x03; mad[5]=0xE1;
  mad[0]=madCRC(mad+1,31); // for two sectors, this should be 0xF3
  if (mad[0]!=0xF3) return false;
  uint8_t madTrailer[16]={0xA0,0xA1,0xA2,0xA3,0xA4,0xA5,0x78,0x77,
                          0x88,0xC1,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
  if (!reselect(t) || !authKey(t,0,KEY_DEFAULT)) return false;
  if (!nfc.mifareclassic_WriteDataBlock(1,mad)) return false;
  if (!nfc.mifareclassic_WriteDataBlock(2,mad+16)) return false;
  if (!nfc.mifareclassic_WriteDataBlock(3,madTrailer)) return false;
  // Stage 3: public NDEF keys on sectors 1 & 2. Never write UID block 0.
  uint8_t ndefTrailer[16]={0xD3,0xF7,0xD3,0xF7,0xD3,0xF7,0x7F,0x07,
                           0x88,0x40,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_DEFAULT)) return false;
    if (!nfc.mifareclassic_WriteDataBlock(s*4+3,ndefTrailer)) return false;
  }
  return true;
}
// On an OWN, previously NDEF-formatted Classic tag, the public NDEF sectors
// have KEY_NDEF. Never change MAD or trailer keys again for a re-write.
bool writeClassicOwned(const Tag& t, const uint8_t raw[NDEF_CAP]) {
  if (t.family!=F_CLASSIC_NDEF || !isOwned(t.hex)) return false;
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_NDEF)) return false;
    for (uint8_t o=0;o<3;o++) {
      uint8_t block=s*4+o;
      uint8_t *payload=(uint8_t*)(raw+(s-1)*48+o*16);
      if (!nfc.mifareclassic_WriteDataBlock(block,payload)) return false;
      uint8_t check[16];
      if (!nfc.mifareclassic_ReadDataBlock(block,check)) return false;
      if (memcmp(check,payload,16)!=0) return false;
    }
  }
  return true;
}
bool classicNdefIsEmpty(const Tag &t) {
  if (t.family!=F_CLASSIC_NDEF || !reselect(t)) return false;
  uint8_t all[96]={0};
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_NDEF)) return false;
    for (uint8_t o=0;o<3;o++) {
      if (!nfc.mifareclassic_ReadDataBlock(s*4+o,all+(s-1)*48+o*16)) return false;
    }
  }
  if (all[0]!=0x03 || all[1]!=0x00 || all[2]!=0xFE) return false;
  for (uint8_t i=3;i<96;i++) if (all[i]!=0) return false;
  return true;
}

bool writeNtagEmpty(const Tag& t,const uint8_t raw[NDEF_CAP],uint8_t n) {
  if (!reselect(t)) return false;
  uint8_t pages=(n+3)/4;
  for (uint8_t i=0;i<pages;i++) {
    uint8_t payload[4]={0};
    for (int k=0;k<4;k++) if ((unsigned)(i*4+k)<n) payload[k]=raw[i*4+k];
    if (!nfc.ntag2xx_WritePage(i+4,payload)) return false;
    uint8_t check[4];
    if (!nfc.ntag2xx_ReadPage(i+4,check) || memcmp(check,payload,4)!=0) return false;
  }
  return true;
}

bool verifyPayload(const Tag &t,Kind kind,const String &value) {
  Kind got=KIND_NONE; String observed;
  if (!reselect(t)) return false;
  bool ok=false;
  if (t.family==F_CLASSIC_NDEF || t.family==F_CLASSIC_DEFAULT) ok=readClassicNdef(t,got,observed);
  else if (t.family==F_NTAG) ok=readNtagNdef(t,got,observed);
  Serial.println("\n--- READBACK ---");
  Serial.print("Target UID: "); Serial.println(t.hex);
  Serial.print("Expected: "); Serial.println(value);
  Serial.print("Observed: "); Serial.println(observed);
  Serial.printf("Type match: %d, payload match: %d\n",got==kind,observed==value);
  return ok && got==kind && observed==value;
}

bool confirmation(const Tag &t,const char* action) {
  header("CONFIRM BLANK TAG");
  drawShort("TARGET UID:",32,19,C_WHITE);
  drawShort(t.hex,47);
  drawShort("OWN TEST TAG ONLY!",74,19,C_PINK);
  drawShort(action,90);
  drawShort("KEEP TAG STEADY",110,19,C_GREEN);
  footer("RIGHT : confirm", "LEFT / HOLD : abort");
  while (true) {
    Event e=joy();
    if (e==EV_RIGHT || e==EV_CLICK) return true;
    if (e==EV_HOLD || e==EV_LEFT) return false;
    delay(12);
  }
}
void doWritePayload(Kind kind,const String& value,const char* title) {
  uint8_t ndef[NDEF_CAP], n=0;
  if (!encodeNdef(kind,value,ndef,n)) {
    resultScreen("PAYLOAD ERROR","Maximum 78 UTF8 bytes","No card was changed",false);
    return;
  }
  Tag t;
  if (!waitForCard(t,title,"Place EMPTY test tag")) return;
  t.family=familyOf(t);
  bool canRewrite=(t.family==F_CLASSIC_NDEF && isOwned(t.hex) && classicNdefIsEmpty(t));
  bool eligible=false;
  if (t.family==F_CLASSIC_DEFAULT) eligible=checkEmptyClassic(t);
  else if (t.family==F_CLASSIC_NDEF) eligible=canRewrite;
  else if (t.family==F_NTAG) eligible=checkEmptyNtag(t,n);
  if (!eligible) {
    resultScreen("WRITE REFUSED","Use blank lab card","Or ERASE your own",false);
    return;
  }
  if (findRecord(t.hex)<0 && savedCount>=MAX_RECORDS) {
    resultScreen("STORAGE FULL","Save slot unavailable","No tag modified",false);return;
  }
  if (!confirmation(t,canRewrite?"REWRITE ERASED TAG":"NDEF text / URL")) return;
  // Reselect and confirm identity; this catches swapping the tag mid-operation.
  if (!reselect(t)) {
    resultScreen("TAG CHANGED","Remove/retry", "UID mismatch / not present",false);
    return;
  }
  header("WRITING / NDEF");
  drawShort("KEEP CARD STILL",45,19,C_PINK);
  drawShort(t.hex,63,19,C_WHITE);
  footer("Please do not remove", "Writing+verifying...");
  Serial.print("WRITE target UID: "); Serial.println(t.hex);
  bool written=false;
  if (t.family==F_CLASSIC_DEFAULT) {
    written=writeClassicEmpty(t,ndef);
    if (written) t.family=F_CLASSIC_NDEF;
  } else if (canRewrite) written=writeClassicOwned(t,ndef);
  else if (t.family==F_NTAG) written=writeNtagEmpty(t,ndef,n);
  bool checked=written && verifyPayload(t,kind,value);
  if (checked) {
    bool registered=markOwned(t.hex);
    bool archived=archiveWritten(t,kind,value,true);
    Serial.printf("WRITE VERIFIED / OWNED=%d / STORAGE=%d\n",registered,archived);
    resultScreen((registered && archived)?"WRITE SAVED":"WRITE VERIFIED",
                 (registered && archived)?"SAVED + VERIFIED":"FLASH SAVE FAILED",
                 value,registered && archived);
  } else {
    Serial.println("WRITE OR READBACK FAILED");
    resultScreen("WRITE FAILED","NOT VERIFIED","TAG MAY BE PARTIAL",false);
  }
}

// --------------------------------------------------------------------
// Small on-device ASCII editor: UP/DOWN character, RIGHT append,
// LEFT erase, CLICK done, HOLD cancel. Serial can supply arbitrary UTF-8.
// --------------------------------------------------------------------
bool editWithJoystick(Kind kind, String &out) {
  const char *chars=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789:/._-?&=%+#@!";
  const int count=strlen(chars);
  int pos=1;
  String text="";
  while (true) {
    header(kind==KIND_URL?"EDIT URL":"EDIT TEXT");
    drawShort("Character:",27,19,C_GRAY);
    tft.drawRoundRect(45,41,38,37,5,C_PURPLE);
    setText(3,C_CYAN,54,48); tft.print(chars[pos]);
    drawShort(String("Bytes: ")+text.length()+"/78",86,19,C_WHITE);
    lines(text,99,19,3);
    footer("UP/DOWN char RIGHT add", "LEFT del PRESS done");
    Event e=EV_NONE;
    while ((e=joy())==EV_NONE) delay(10);
    if (e==EV_HOLD) return false;
    if (e==EV_UP) pos=(pos+1)%count;
    if (e==EV_DOWN) pos=(pos+count-1)%count;
    if (e==EV_LEFT && text.length()) text.remove(text.length()-1);
    if (e==EV_RIGHT && text.length()<MAX_VALUE_BYTES) text+=(char)chars[pos];
    if (e==EV_CLICK && text.length()) { out=text; return true; }
  }
}
void writeMenu() {
  const char *opts[]={"DEMO URL","EDIT TEXT / JOY","EDIT URL / JOY","SERIAL DRAFT"};
  int ix=0;
  while (true) {
    header("WRITE / CONTENT");
    for (int i=0;i<4;i++) {
      int y=33+i*20;
      if (ix==i) tft.fillRoundRect(3,y-3,122,17,3,C_DEEP);
      setText(1,ix==i?C_WHITE:C_GRAY,8,y);
      tft.print(ix==i?"> ":"  "); tft.print(opts[i]);
    }
    footer("UP/DOWN : choose", "RIGHT : continue");
    Event e=EV_NONE;
    while ((e=joy())==EV_NONE) delay(10);
    if (e==EV_HOLD || e==EV_LEFT) return;
    if (e==EV_UP) ix=(ix+3)%4;
    if (e==EV_DOWN) ix=(ix+1)%4;
    if (e!=EV_CLICK && e!=EV_RIGHT) continue;
    Kind k=KIND_NONE;
    String v;
    if (ix==0) { k=KIND_URL; v=DEMO_URL; }
    else if (ix==1 || ix==2) {
      k=(ix==1)?KIND_TEXT:KIND_URL;
      if (!editWithJoystick(k,v)) return;
      draftKind=k; draftText=v;
    } else { k=draftKind; v=draftText; }
    if (k!=KIND_URL && k!=KIND_TEXT) {
      resultScreen("NO DRAFT","Send TEXT: or URL:","via Serial Monitor",false);
      return;
    }
    doWritePayload(k,v,"WRITE / FIRST CARD");
    return;
  }
}
void doClone() {
  static Record src;
  if (!activeRecord(src)) {
    resultScreen("NO SOURCE","Select in STORAGE","COPY a demo tag first",false);return;
  }
  Kind kind=(Kind)src.kind;
  String value=src.value;
  if ((kind!=KIND_URL && kind!=KIND_TEXT) || !value.length()) {
    resultScreen("NO NDEF TO CLONE","UID / blocks only","Cannot clone raw RF",false);return;
  }
  if(!isOwned(src.uid) && !legacyDemoAuthorized(kind,value)) {
    resultScreen("LAB CLONE ONLY","Unknown tag payload","Use your own demo",false);return;
  }
  Tag t;
  if (!waitForCard(t,"CLONE / TARGET","Present SECOND blank")) return;
  if (strcmp(t.hex,src.uid)==0) {
    resultScreen("SAME SOURCE TAG","Use second card","UID must differ",false);return;
  }
  t.family=familyOf(t);
  uint8_t raw[NDEF_CAP],len=0;
  if (!encodeNdef(kind,value,raw,len)) {
    resultScreen("STORED DATA ERROR","Cannot encode NDEF","No writing attempted",false);return;
  }
  bool canRewrite=(t.family==F_CLASSIC_NDEF && isOwned(t.hex) && classicNdefIsEmpty(t));
  bool eligible=(t.family==F_CLASSIC_DEFAULT)?checkEmptyClassic(t):
    (t.family==F_CLASSIC_NDEF)?canRewrite:
    (t.family==F_NTAG)?checkEmptyNtag(t,len):false;
  if (!eligible) {
    resultScreen("CLONE REFUSED","Not a blank demo tag","No data written",false);return;
  }
  Serial.printf("CLONE SOURCE slot=%u UID=%s NDEF=%s\\n",activeSlot,src.uid,value.c_str());
  if (!confirmation(t,"CLONE SAVED NDEF")) return;
  if (!reselect(t)) {resultScreen("TARGET CHANGED","Retry","UID mismatch",false);return;}
  header("CLONING NDEF");
  drawShort("SOURCE FROM STORAGE",48,19,C_WHITE);
  drawShort("KEEP TARGET STILL",64,19,C_GRAY);
  footer("WRITING NDEF DATA", "NOT UID / RF SIGNAL");
  bool written=(t.family==F_CLASSIC_DEFAULT)?writeClassicEmpty(t,raw):
    canRewrite?writeClassicOwned(t,raw):
    (t.family==F_NTAG)?writeNtagEmpty(t,raw,len):false;
  if (written && t.family==F_CLASSIC_DEFAULT) t.family=F_CLASSIC_NDEF;
  bool checked=written && verifyPayload(t,kind,value);
  if (checked) {
    bool registered=markOwned(t.hex);
    bool archived=archiveWritten(t,kind,value,false); // keep source selected
    Serial.printf("CLONE VERIFIED SOURCE=%s TARGET=%s stored=%d owned=%d\\n",
      src.uid,t.hex,archived,registered);
    resultScreen((registered&&archived)?"CLONE VERIFIED":"CLONE PARTIAL",
                 (registered&&archived)?"DATA MATCH + SAVED":"FLASH SAVE FAILED",
                 value,registered&&archived);
  } else resultScreen("CLONE FAILED","NOT VERIFIED","Target may be partial",false);
}
void doVerify() {
  static Record src;
  if (!activeRecord(src)) {
    resultScreen("NO SOURCE","Choose STORAGE","Or COPY first",false);return;
  }
  Kind kind=(Kind)src.kind;
  String value=src.value;
  if ((kind!=KIND_URL && kind!=KIND_TEXT) || !value.length()) {
    resultScreen("NO NDEF SOURCE","UID / blocks only","Nothing to compare",false);return;
  }
  Tag t;
  if (!waitForCard(t,"VERIFY TARGET","Present second tag")) return;
  if (strcmp(t.hex,src.uid)==0) {
    resultScreen("SOURCE CARD","Use second card","Comparison not valid",false);return;
  }
  t.family=familyOf(t);
  header("VERIFY / STORAGE");
  drawShort(src.uid,37,19,C_WHITE);
  drawShort(t.hex,53,19,C_CYAN);
  footer("COMPARE NDEF", "READ ONLY");
  bool match=verifyPayload(t,kind,value);
  resultScreen(match?"VERIFY PASS":"VERIFY FAIL",match?"SAVED DATA MATCH":"MISSING / DIFFERENT",
               match?value:"NDEF readback mismatch",match);
}

// --------------------------------------------------------------------
// ERASE NDEF DATA on verified OWN test cards only. Does not delete UID,
// manufacturer block, keys, lock bits, or the NFC Forum formatting.
// Erase means replacing the NDEF TLV with an empty message and zeroing
// the blocks/pages occupied by OUR prior NDEF message.
// --------------------------------------------------------------------
bool eraseClassicNdef(const Tag& t) {
  if (t.family!=F_CLASSIC_NDEF) return false;
  uint8_t empty[96]={0};
  empty[0]=0x03;empty[1]=0x00;empty[2]=0xFE;
  // Authentication uses the NFC Forum public Key A; MAD untouched.
  for (uint8_t s=1;s<=2;s++) {
    if (!reselect(t) || !authKey(t,s,KEY_NDEF)) return false;
    for (uint8_t o=0;o<3;o++) {
      uint8_t block=s*4+o;
      uint8_t *data=empty+(s-1)*48+o*16;
      if (!nfc.mifareclassic_WriteDataBlock(block,data)) return false;
      uint8_t check[16];
      if (!nfc.mifareclassic_ReadDataBlock(block,check) || memcmp(check,data,16)!=0) return false;
    }
  }
  return classicNdefIsEmpty(t);
}
bool eraseNtagNdef(const Tag& t, uint8_t previouslyUsed) {
  if (t.family!=F_NTAG || previouslyUsed<3 || previouslyUsed>NDEF_CAP) return false;
  if (!reselect(t)) return false;
  uint8_t cc[4];
  if (!nfc.ntag2xx_ReadPage(3,cc) || cc[0]!=0xE1 || cc[2]==0) return false;
  if (previouslyUsed>cc[2]*8U || (cc[3]&0x0F)!=0) return false;
  uint8_t pages=(previouslyUsed+3)/4;
  for (uint8_t p=0;p<pages;p++) {
    uint8_t data[4]={0};
    if (p==0) {data[0]=0x03;data[1]=0x00;data[2]=0xFE;}
    if (!nfc.ntag2xx_WritePage(p+4,data)) return false;
    uint8_t check[4];
    if (!nfc.ntag2xx_ReadPage(p+4,check) || memcmp(check,data,4)!=0) return false;
  }
  if (!reselect(t)) return false;
  for (uint8_t p=0;p<pages;p++) {
    uint8_t data[4];
    if (!nfc.ntag2xx_ReadPage(p+4,data)) return false;
    for (uint8_t i=0;i<4;i++) {
      uint8_t expected=(p==0 && i==0)?0x03:((p==0 && i==2)?0xFE:0x00);
      if (data[i]!=expected) return false;
    }
  }
  return true;
}
void markRecordNdefErased(const char* uid) {
  int index=findRecord(uid);
  if (index<0) return;
  static Record r;
  if (!loadRecord(index,r)) return;
  r.kind=KIND_NONE;
  memset(r.value,0,sizeof(r.value));
  // Old NDEF sectors now no longer contain captured user data.
  for (int block=4;block<=10;block++) {
    if (block%4==3) continue;
    memset(r.data[block],0,16);
    r.valid[block>>3]&=(uint8_t)~(1U<<(block&7));
  }
  r.blocksRead=0;
  for (int b=0;b<64;b++) if (getValid(r,b)) r.blocksRead++;
  r.hash=hashRecord(r);
  char key[16];snprintf(key,sizeof(key),"r%u",(unsigned)index);
  if (prefs.putBytes(key,&r,sizeof(r))!=sizeof(r))
    Serial.println("WARNING: erase succeeded, archive update failed");
}
void doErase() {
  static Record src;
  if (!activeRecord(src) || src.kind==KIND_NONE) {
    resultScreen("NO SOURCE","Choose STORAGE","Select own NDEF tag",false);return;
  }
  Tag t;
  if (!waitForCard(t,"ERASE MY NDEF","Present SAVED demo tag")) return;
  if (strcmp(t.hex,src.uid)!=0) {
    resultScreen("WRONG TARGET","UID != saved source","No erase attempted",false);return;
  }
  t.family=familyOf(t);
  if (t.family!=F_CLASSIC_NDEF && t.family!=F_NTAG) {
    resultScreen("ERASE REFUSED","No public NDEF","Unknown/protected tag",false);return;
  }
  Kind kind=KIND_NONE;
  String value;
  bool readable=(t.family==F_CLASSIC_NDEF)?readClassicNdef(t,kind,value):readNtagNdef(t,kind,value);
  if (!readable || kind==KIND_NONE || !value.length()) {
    resultScreen("ERASE REFUSED","NDEF not readable","No data erased",false);return;
  }
  bool ours=isOwned(t.hex);
  bool prev=legacyDemoAuthorized(kind,value);
  if (!ours && !prev) {
    resultScreen("ERASE REFUSED","Not a known demo","Protected by design",false);return;
  }
  Serial.printf("ERASE CANDIDATE UID=%s, kind=%d, stored=%d, oldLink=%d\n",t.hex,kind,ours,prev);
  Serial.print("NDEF BEFORE: "); Serial.println(value);
  uint8_t raw[NDEF_CAP],oldLen=0;
  if (!encodeNdef(kind,value,raw,oldLen)) {
    resultScreen("ERASE REFUSED","Unknown NDEF size","No write attempted",false);return;
  }
  header("ERASE / CONFIRM");
  drawShort(String("UID: ")+t.hex,31,19,C_WHITE);
  drawShort("DELETE NDEF PAYLOAD?",52,19,C_RED);
  lines(value,68,19,3);
  drawShort("KEEP ORIGINAL UID",111,19,C_GREEN);
  footer("RIGHT : ERASE CONTENT", "LEFT : cancel");
  while (true) {
    Event e=joy();
    if (e==EV_LEFT || e==EV_HOLD) return;
    if (e==EV_RIGHT || e==EV_CLICK) break;
    delay(12);
  }
  if (!reselect(t)) {resultScreen("TAG CHANGED","Try again","No write attempted",false);return;}
  header("ERASING / NDEF");
  drawShort("Keep tag stationary",55,19,C_PINK);
  footer("ERASE NDEF ONLY", "VERIFYING... ");
  bool erased=(t.family==F_CLASSIC_NDEF)?eraseClassicNdef(t):eraseNtagNdef(t,oldLen);
  if (!erased) {
    resultScreen("ERASE FAILED","No confirmation","Tag may be partial",false);return;
  }
  bool marked=markOwned(t.hex);
  markRecordNdefErased(t.hex);
  Serial.printf("ERASE VERIFIED UID=%s; owns=%d\n",t.hex,marked);
  resultScreen("ERASE SUCCESS","NDEF IS EMPTY","UID / KEYS KEPT",true);
}

// --------------------------------------------------------------------
// EXPERIMENTAL NDEF-only emulation, selected from STORAGE.
// Type-4 ISO14443-4 target with a synthetic fixed UID; does NOT emulate
// MIFARE Classic authentication, UID, protected cards, or payment systems.
// PN532 target mode support varies with phone/reader/antenna/firmware.
// Raw SPI has explicit bounded waits; Adafruit's AsTarget/getDataTarget
// APIs do not expose the timeouts needed for joystick escape.
// --------------------------------------------------------------------
SPISettings emuSpiSettings(1000000, LSBFIRST, SPI_MODE0);
uint8_t emuReply[248];
void emuSelect() {
  digitalWrite(TFT_CS,HIGH);
  SPI.beginTransaction(emuSpiSettings);
  digitalWrite(PN532_CS,LOW);
  delayMicroseconds(5);
}
void emuDeselect(){digitalWrite(PN532_CS,HIGH);SPI.endTransaction();}
void emuAbort(){
  uint8_t ack[]={0x00,0x00,0xFF,0x00,0xFF,0x00};
  emuSelect(); SPI.transfer(0x01);
  for(uint8_t b:ack)SPI.transfer(b);
  emuDeselect();delay(18);
}
bool emuReady(uint16_t timeoutMs){
  unsigned long start=millis();
  while(millis()-start<timeoutMs){
    emuSelect();SPI.transfer(0x02);
    uint8_t stat=SPI.transfer(0x00);
    emuDeselect();
    if(stat & 0x01) return true;
    delay(3);
  }
  return false;
}
int emuCommand(uint8_t opcode,const uint8_t* args,uint8_t count,uint16_t timeoutMs){
  if(count>230) return -1;
  uint8_t len=count+2;
  uint8_t sum=(uint8_t)(0xD4+opcode);
  emuSelect();
  SPI.transfer(0x01);
  SPI.transfer(0x00);SPI.transfer(0x00);SPI.transfer(0xFF);
  SPI.transfer(len);SPI.transfer((uint8_t)(0-len));
  SPI.transfer(0xD4);SPI.transfer(opcode);
  for(uint8_t i=0;i<count;i++){SPI.transfer(args[i]);sum+=args[i];}
  SPI.transfer((uint8_t)(0-sum));SPI.transfer(0x00);
  emuDeselect();
  if(!emuReady(150)){emuAbort();return -1;}
  const uint8_t ack[]={0x00,0x00,0xFF,0x00,0xFF,0x00};
  bool good=true;
  emuSelect();SPI.transfer(0x03);
  for(uint8_t a:ack)if(SPI.transfer(0x00)!=a)good=false;
  emuDeselect();
  if(!good || !emuReady(timeoutMs)){emuAbort();return -1;}
  emuSelect();SPI.transfer(0x03);
  uint8_t pre0=SPI.transfer(0),pre1=SPI.transfer(0),pre2=SPI.transfer(0);
  uint8_t size=SPI.transfer(0),cs=SPI.transfer(0);
  if(pre0 || pre1 || pre2!=0xFF || size<2 || size>242 ||
     (uint8_t)(size+cs)!=0) {emuDeselect();emuAbort();return -1;}
  uint8_t dir=SPI.transfer(0), responseOpcode=SPI.transfer(0);
  uint8_t check=(uint8_t)(dir+responseOpcode);
  uint8_t payload=(uint8_t)(size-2);
  for(uint8_t i=0;i<payload;i++) {emuReply[i]=SPI.transfer(0);check+=emuReply[i];}
  check+=(uint8_t)SPI.transfer(0);
  uint8_t post=SPI.transfer(0);
  emuDeselect();
  if(dir!=0xD5 || responseOpcode!=(uint8_t)(opcode+1) || check || post) return -1;
  return payload;
}
bool emuReinitReader(){
  emuAbort();
  digitalWrite(TFT_CS,HIGH);
  bool ok=nfc.begin();
  ok=ok && nfc.getFirmwareVersion()!=0 && nfc.SAMConfig();
  if(ok)nfc.setPassiveActivationRetries(0x01);
  Serial.printf("PN532 after EMULATE: %s\n",ok?"READY":"NOT READY");
  return ok;
}
// Keep the APDU helper signature limited to built-in types.
// The Arduino .ino auto-prototype generator can otherwise insert a prototype
// for this function before the definition of a custom Type4Session struct.
uint8_t type4Answer(const uint8_t* q,int n,const uint8_t* ndef,int ndefSize,
                    bool& application,uint8_t& currentFile,bool& ndefRead,
                    uint8_t out[65]) {
  const uint8_t aid[]={0xD2,0x76,0x00,0x00,0x85,0x01,0x01};
  const uint8_t cc[]={0x00,0x0F,0x20,0x00,0x3B,0x00,0x34,0x04,
                      0x06,0xE1,0x04,0x00,0x60,0x00,0xFF};
  uint16_t status=0x6D00;
  uint8_t answerLen=0;
  if(n>=5 && q[0]==0x00 && q[1]==0xA4) {
    uint8_t lc=q[4];
    status=0x6A82;
    if(n>=5+lc && q[2]==0x04 && lc==sizeof(aid) &&
       memcmp(q+5,aid,sizeof(aid))==0) {
      application=true;currentFile=0;status=0x9000;
    } else if(application && n>=7 && q[2]==0x00 && lc==2 &&
              q[5]==0xE1 && (q[6]==0x03 || q[6]==0x04)) {
      currentFile=q[6];status=0x9000;
    }
  } else if(n>=5 && q[0]==0x00 && q[1]==0xB0) {
    uint16_t offset=((uint16_t)q[2]<<8)|q[3];
    int expected=q[4]?q[4]:256;
    status=0x6986;
    if(application && (currentFile==3 || currentFile==4)) {
      const uint8_t* file=(currentFile==3)?cc:ndef;
      int fileLen=(currentFile==3)?sizeof(cc):ndefSize;
      if(offset>=fileLen)status=0x6B00;
      else {
        if(expected>58)expected=58;
        if(expected>fileLen-offset)expected=fileLen-offset;
        answerLen=(uint8_t)expected;
        memcpy(out,file+offset,answerLen);
        status=0x9000;
        if(currentFile==4 && answerLen>0)ndefRead=true;
      }
    }
  }
  out[answerLen++]=(uint8_t)(status>>8);
  out[answerLen++]=(uint8_t)status;
  return answerLen;
}

void doEmulate(){
  static Record src;
  if(!activeRecord(src)){
    resultScreen("NO SOURCE","Open STORAGE","Choose a saved tag",false);return;
  }
  Kind kind=(Kind)src.kind;
  String value=src.value;
  if((kind!=KIND_URL && kind!=KIND_TEXT) || !value.length()){
    resultScreen("NO NDEF","UID is not enough","Type-4 NDEF only",false);return;
  }
  if(!isOwned(src.uid) && !legacyDemoAuthorized(kind,value)){
    resultScreen("DEMO ONLY","Unknown card source","Use your own NDEF",false);return;
  }
  uint8_t tlv[NDEF_CAP],used=0;
  if(!encodeNdef(kind,value,tlv,used)){
    resultScreen("NDEF ERROR","Stored data invalid","No emulation",false);return;
  }
  // NFC Forum Type 4 NDEF file: two-byte big-endian NLEN, then NDEF message.
  uint8_t ndef[2+NDEF_CAP]={0};
  uint8_t messageLen=tlv[1];
  ndef[0]=0;ndef[1]=messageLen;
  memcpy(ndef+2,tlv+2,messageLen);
  header("EMULATE / BETA");
  drawShort("NDEF from STORAGE",32,19,C_WHITE);
  drawShort("UID IS SYNTHETIC",49,19,C_GRAY);
  drawShort("HOLD PHONE NEAR",68,19,C_CYAN);
  drawShort("MAX 20 SECONDS",88,19,C_WHITE);
  footer("LEFT : CANCEL", "NOT CLASSIC CLONE");
  Serial.printf("EMULATE Type4 NDEF slot=%u sourceUID=%s bytes=%u\n",
                activeSlot,src.uid,messageLen);
  // TgInitAsTarget: passive 106-kbps ISO14443-A, generic fixed identity.
  uint8_t target[37]={0};
  target[0]=0x05;target[1]=0x04;target[2]=0x00;
  target[3]=0x12;target[4]=0x34;target[5]=0x56;
  target[6]=0x20;target[7]=0x01;target[8]=0xFE;
  target[25]=0xFF;target[26]=0xFF;
  int response=emuCommand(0x8C,target,sizeof(target),3000);
  if(response<1){
    emuReinitReader();
    resultScreen("NO NFC READER","Target timed out","Try a phone scan",false);return;
  }
  bool application=false;
  uint8_t currentFile=0;
  bool ndefRead=false;
  unsigned long started=millis();
  while(millis()-started<20000UL){
    Event e=joy();
    if(e==EV_LEFT || e==EV_HOLD)break;
    response=emuCommand(0x86,nullptr,0,750);
    if(response<5 || emuReply[0]!=0) break;
    uint8_t reply[65]={0};
    uint8_t n=type4Answer(emuReply+1,response-1,ndef,2+messageLen,application,currentFile,ndefRead,reply);
    int sent=emuCommand(0x8E,reply,n,750);
    if(sent<1 || emuReply[0]!=0) break;
  }
  bool reinit=emuReinitReader();
  Serial.printf("Type4 EMULATE session: NDEF_READ=%d PN532_READY=%d\n",ndefRead,reinit);
  resultScreen(ndefRead?"NDEF EXCHANGED":"SESSION ENDED",
               ndefRead?"PHONE READ REQUEST":"NO VERIFIED READ",
               reinit?"RF emulation is limited":"PN532 reset may be needed",ndefRead && reinit);
}

// Flash storage is the hub for all actions. RIGHT selects the record and
// opens its actions; UP/DOWN navigates. No operation guesses from clipboard.
void doStorageActions() {
  int option=0;
  const char* opts[]={"USE SOURCE","DETAIL / SERIAL","CLONE TO TAG","EMULATE NDEF","VERIFY CLONE","ERASE OWN NDEF","BACK"};
  while (true) {
    static Record r;
    if (!activeRecord(r)) return;
    header("STORAGE / ACTIONS");
    drawShort(String("SOURCE: ")+r.uid,25,19,C_CYAN);
    for(int i=0;i<7;i++){
      int y=43+i*13;
      if(i==option) tft.fillRect(4,y-2,120,12,C_DEEP);
      setText(1,i==option?C_WHITE:C_GRAY,8,y);tft.print(opts[i]);
    }
    footer("UP/DOWN : CHOOSE","RIGHT : OPEN");
    Event e=EV_NONE;
    while((e=joy())==EV_NONE) delay(10);
    if(e==EV_LEFT || e==EV_HOLD) return;
    if(e==EV_UP){option=(option+6)%7;continue;}
    if(e==EV_DOWN){option=(option+1)%7;continue;}
    if(e!=EV_RIGHT && e!=EV_CLICK) continue;
    if(option==0) {resultScreen("SOURCE ACTIVE","Selected from flash",r.uid);return;}
    if(option==1) {printRecord(r);resultScreen("SERIAL DETAIL","Record printed","See 115200 monitor");}
    if(option==2) doClone();
    if(option==3) doEmulate();
    if(option==4) doVerify();
    if(option==5) doErase();
    if(option==6) return;
  }
}
void doStorage() {
  if(!savedCount){resultScreen("STORAGE EMPTY","Use COPY or WRITE","Nothing saved yet",false);return;}
  while(true){
    static Record r;
    if(!loadRecord(savedPos,r)) {
      resultScreen("FLASH RECORD BAD","Cannot load source","Check Serial",false);return;
    }
    header("UPGRADE / STORAGE");
    drawShort(String("SLOT ")+String(savedPos+1)+" / "+String(savedCount),26,19,C_WHITE);
    drawShort(String("UID: ")+r.uid,43,19,C_CYAN);
    drawShort(String("BLOCKS: ")+String(r.blocksRead)+" / 48",60,19,C_WHITE);
    drawShort(r.kind!=KIND_NONE?"NDEF AVAILABLE":"UID/DIAGNOSTIC ONLY",77,19,
              r.kind!=KIND_NONE?C_GREEN:C_GRAY);
    lines(r.kind!=KIND_NONE?String(r.value):"NO NDEF PAYLOAD",92,19,3);
    if(savedPos==activeSlot) drawShort("* ACTIVE SOURCE",126,19,C_GREEN);
    footer("UP/DOWN BROWSE", "RIGHT SELECT / ACTIONS");
    Event e=EV_NONE;
    while((e=joy())==EV_NONE) delay(12);
    if(e==EV_LEFT || e==EV_HOLD) return;
    if(e==EV_UP){savedPos=(savedPos+savedCount-1)%savedCount;continue;}
    if(e==EV_DOWN){savedPos=(savedPos+1)%savedCount;continue;}
    if(e==EV_RIGHT || e==EV_CLICK){
      if(selectActive(savedPos)) doStorageActions();
    }
  }
}

void checkSerial() {
  if (!Serial.available()) return;
  String cmd=Serial.readStringUntil('\n');
  cmd.trim();
  Kind k=KIND_NONE;
  String value;
  if (cmd.startsWith("TEXT:")) { k=KIND_TEXT; value=cmd.substring(5); }
  else if (cmd.startsWith("URL:")) { k=KIND_URL; value=cmd.substring(4); }
  else if (cmd.equalsIgnoreCase("INFO")) {
    Serial.println("Commands: TEXT:<UTF-8> | URL:<URL> | INFO");
    Serial.print("Saved card records: ");Serial.println(savedCount);
    Serial.print("Draft: ");Serial.println(draftText);
    Serial.print("Storage source slot: ");Serial.println(activeSlot);
    static Record selected;
    if(activeRecord(selected)) {Serial.print("Storage source UID: ");Serial.println(selected.uid);}
    return;
  } else {
    Serial.println("Unknown command. Try TEXT:Hello or URL:https://example.com");
    return;
  }
  if (value.length()==0 || value.length()>MAX_VALUE_BYTES) {
    Serial.println("Draft rejected: must contain 1..78 UTF-8 bytes");return;
  }
  draftKind=k; draftText=value;
  prefs.putUChar("draftKind",k);
  prefs.putString("draftText",value);
  Serial.print("DRAFT LOADED: ");Serial.println(value);
  Serial.println("Joystick: WRITE > SERIAL DRAFT");
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(90);
  delay(250);
  pinMode(JB,INPUT_PULLUP);
  analogReadResolution(12);
  pinMode(TFT_CS,OUTPUT); digitalWrite(TFT_CS,HIGH);
  pinMode(PN532_CS,OUTPUT); digitalWrite(PN532_CS,HIGH);
  SPI.begin(18,19,23);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(2); // 128 x 160 portrait
  tft.setTextWrap(false);
  bootScreen();
  if (!prefs.begin("omni-nfc-v1",false)) {
    header("FLASH ERROR"); drawShort("NVS unavailable",67,19,C_RED);
    Serial.println("ERROR: Preferences.begin failed");
    while (true) delay(1000);
  }
  savedCount=prefs.getUChar("count",0);
  if (savedCount>MAX_RECORDS) savedCount=0;
  activeSlot=prefs.getUChar("active",0);
  if (activeSlot>=savedCount) activeSlot=0;
  savedPos=activeSlot;
  draftKind=(Kind)prefs.getUChar("draftKind",KIND_URL);
  draftText=prefs.getString("draftText",DEMO_URL);
  if (draftText.length()>MAX_VALUE_BYTES) draftText=DEMO_URL;
  digitalWrite(TFT_CS,HIGH);
  if (!nfc.begin() || !nfc.getFirmwareVersion() || !nfc.SAMConfig()) {
    header("PN532 ERROR");
    drawShort("CHECK SPI + WIRES",54,19,C_RED);
    Serial.println("ERROR: PN532 not detected / SAM failed");
    while (true) delay(1000);
  }
  nfc.setPassiveActivationRetries(0x01);
  Serial.println("UPGRADE NFC V3 READY (115200)");
  Serial.printf("Saved: %u / %u\n",savedCount,MAX_RECORDS);
  Serial.println("Serial draft: TEXT:Your name  or  URL:https://...");
  Serial.println("COPY -> STORAGE (select) -> CLONE / EMULATE / VERIFY / ERASE");
  Serial.println("CLONE is NDEF DATA only; no UID/RF/credential copying.");
  drawWheel();
}
void loop() {
  checkSerial();
  Event e=joy();
  if (e==EV_DOWN) {
    spinWheel(+1);
  } else if (e==EV_UP) {
    spinWheel(-1);
  } else if (e==EV_RIGHT || e==EV_CLICK) {
    switch (menuPos) {
      case M_SCAN: doScan(false); break;
      case M_COPY: doScan(true); break;
      case M_WRITE: writeMenu(); break;
      case M_STORAGE: doStorage(); break;
      case M_CLONE: doClone(); break;
      case M_EMULATE: doEmulate(); break;
      case M_VERIFY: doVerify(); break;
      case M_ERASE: doErase(); break;
      default: break;
    }
    drawWheel();
  }
  delay(12);
}
