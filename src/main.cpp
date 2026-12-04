nó#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <math.h>

#define PIN_LED1         4
#define PIN_LED2         5
#define PIN_LED3         21
#define PIN_LED4         19
#define PIN_NUT_SW1      17

#define PIN_RL_XADA      13   // Giu nguyen chan G13 (IN2) - Dung che do tha noi INPUT de khoa cung
#define PIN_RL_DU_PHONG  14
#define PIN_RL_QUAT      16

#define PIN_PWM_BLOCK    27
#define PIN_CB_XADA      32
#define PIN_CB_NGANMAT   33
#define PIN_CB_NGANDA    34
#define PIN_CB_MOITRUONG 35

const float NGAT_MAT[] = {0, 6.0, 5.0, 4.0, 2.0};
const float CHAY_MAT[] = {0, 8.5, 7.5, 6.5, 4.5};
const float NGAT_DA[]  = {0, -16.0, -18.0, -20.0, -24.0};

int mucNhiet = 3;
bool khoaPhim = false;
bool dangXaDa = false;
bool locDangChay = false;
bool daChayLanDau = false;
int tocDoLocHienTai = 0;
int cheDoQuat = 0;

float tXaDa = 0, tNganMat = 0, tNganDa = 0, tMoiTruong = 0;
String trangThaiLoi = "BINH THUONG";

unsigned long giayChayLoc = 0;
unsigned long lastSec = 0;
unsigned long batDauXaDa = 0;
unsigned long thoiDiemTatLoc = 0;
unsigned long batDauSuper = 0;
unsigned long lastCloudPush = 0;

String wifiSSID = "";
String wifiPASS = "";
String cloudUrl = "";

Preferences prefs;
WebServer server(80);
DNSServer dnsServer;
bool apMode = false;

// Ham dong/ngat thanh say xa da chong nhieu 100% tren chan G13
void dieuKhienXaDa(bool bat) {
  if (bat) {
    pinMode(PIN_RL_XADA, OUTPUT);
    digitalWrite(PIN_RL_XADA, LOW);  // Dong tiep diem cap 220V thanh say
  } else {
    digitalWrite(PIN_RL_XADA, HIGH);
    pinMode(PIN_RL_XADA, INPUT);     // Tha noi hoan toan -> Ngat tuyet doi khong bao gio tu dong!
  }
}

float docNhietDo(int pin, float r25) {
  long tong = 0;
  for (int i = 0; i < 20; i++) {
    tong += analogRead(pin);
    delayMicroseconds(200);
  }
  float adc = tong / 20.0;
  if (adc < 50 || adc > 4040) return -99.9;
  float rNTC = 3600.0 * (adc / (4095.0 - adc));
  return (1.0 / (log(rNTC / r25) / 3950.0 + 1.0 / 298.15)) - 273.15;
}

void capNhatLedBoPhim() {
  digitalWrite(PIN_LED1, mucNhiet == 1 ? LOW : HIGH);
  digitalWrite(PIN_LED2, mucNhiet == 2 ? LOW : HIGH);
  digitalWrite(PIN_LED3, mucNhiet == 3 ? LOW : HIGH);
  digitalWrite(PIN_LED4, mucNhiet == 4 ? LOW : HIGH);
}

void nhayLedXacNhan() {
  for (int i = 0; i < 2; i++) {
    digitalWrite(PIN_LED1, LOW); digitalWrite(PIN_LED2, LOW);
    digitalWrite(PIN_LED3, LOW); digitalWrite(PIN_LED4, LOW);
    delay(150);
    digitalWrite(PIN_LED1, HIGH); digitalWrite(PIN_LED2, HIGH);
    digitalWrite(PIN_LED3, HIGH); digitalWrite(PIN_LED4, HIGH);
    delay(150);
  }
  capNhatLedBoPhim();
}

void chayLoc(int pct) {
  if (pct > 0) {
    if (!locDangChay && daChayLanDau && (millis() - thoiDiemTatLoc < 180000)) {
      tocDoLocHienTai = 0;
      return;
    }
    if (pct > 85) pct = 85;
    locDangChay = true;
    daChayLanDau = true;
    tocDoLocHienTai = pct;
    ledcWrite(PIN_PWM_BLOCK, map(pct, 0, 100, 0, 255));
  } else {
    if (locDangChay) thoiDiemTatLoc = millis();
    locDangChay = false;
    tocDoLocHienTai = 0;
    ledcWrite(PIN_PWM_BLOCK, 0);
  }
}

void dieuKhienQuat(int mucQuat) {
  cheDoQuat = mucQuat;
  if (mucQuat == 0) {
    digitalWrite(PIN_RL_QUAT, HIGH);
  } else if (mucQuat == 2) {
    digitalWrite(PIN_RL_QUAT, LOW);
  } else if (mucQuat == 1) {
    unsigned long chuKy = millis() % 60000;
    digitalWrite(PIN_RL_QUAT, (chuKy < 45000) ? LOW : HIGH);
  }
}

void kiemTraLoiCamBien() {
  String loi = "";
  if (tNganMat < -50.0)   loi += "LOI CB KHOANG LANH! ";
  if (tNganDa < -50.0)    loi += "LOI CB KHOANG DA! ";
  if (tXaDa < -50.0)      loi += "LOI CB XA DA! ";
  if (tMoiTruong < -50.0) loi += "LOI CB MOI TRUONG! ";
  trangThaiLoi = (loi == "") ? "BINH THUONG" : loi;
}

void guiDuLieuOnline(bool khanCap) {
  if (WiFi.status() != WL_CONNECTED || cloudUrl.length() < 10) return;
  HTTPClient http;
  String url = cloudUrl;
  url += (url.indexOf('?') > 0) ? "&" : "?";
  url += "da=" + String(tNganDa, 1) + "&mat=" + String(tNganMat, 1) +
         "&xada=" + String(tXaDa, 1) + "&mt=" + String(tMoiTruong, 1) +
         "&loc=" + String(tocDoLocHienTai) + "&err=" + (khanCap ? "1" : "0");
  http.begin(url);
  http.setTimeout(3000);
  http.GET();
  http.end();
}

void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
  html += "<title>Toshiba Inverter IoT</title><style>";
  html += "body{font-family:Arial,sans-serif;background:#0f172a;color:#f8fafc;margin:0;padding:15px;text-align:center}";
  html += ".card{background:#1e293b;border-radius:12px;padding:15px;margin-bottom:12px;box-shadow:0 4px 6px rgba(0,0,0,0.3)}";
  html += ".grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}";
  html += ".val{font-size:24px;font-weight:bold;color:#38bdf8}.lbl{font-size:13px;color:#94a3b8}";
  html += ".btn{padding:12px;border:none;border-radius:8px;font-weight:bold;color:#fff;cursor:pointer;width:100%;margin-top:6px;font-size:15px}";
  html += ".b-on{background:#0284c7}.b-sup{background:#dc2626}.b-lock{background:#d97706}.b-off{background:#334155}";
  html += "input{width:92%;padding:10px;margin:5px 0;border-radius:6px;border:1px solid #475569;background:#0f172a;color:#fff}";
  html += "</style></head><body>";
  html += "<h2>TU LANH TOSHIBA INVERTER</h2>";
  html += "<div class='card' style='background:" + String(trangThaiLoi == "BINH THUONG" ? "#065f46" : "#991b1b") + "'>";
  html += "<b>TRANG THAI: <span id='err'>" + trangThaiLoi + "</span></b></div>";
  html += "<div class='grid'>";
  html += "<div class='card'><div class='lbl'>KHOANG DA</div><div class='val' id='da'>" + String(tNganDa, 1) + " &deg;C</div></div>";
  html += "<div class='card'><div class='lbl'>KHOANG LANH</div><div class='val' id='mat'>" + String(tNganMat, 1) + " &deg;C</div></div>";
  html += "<div class='card'><div class='lbl'>DAN XA DA</div><div class='val' id='xd'>" + String(tXaDa, 1) + " &deg;C</div></div>";
  html += "<div class='card'><div class='lbl'>MOI TRUONG</div><div class='val' id='mt'>" + String(tMoiTruong, 1) + " &deg;C</div></div>";
  html += "</div>";
  html += "<div class='card'><div class='lbl'>HOAT DONG HE THONG</div>";
  html += "<p>Loc Inverter: <b id='loc'>" + String(tocDoLocHienTai) + "%</b> | Quat: <b id='quat'>" + String(cheDoQuat == 2 ? "100%" : (cheDoQuat == 1 ? "Ha tai" : "Nghi")) + "</b></p>";
  html += "<p>Xa da: <b id='st_xd'>" + String(dangXaDa ? "DANG DOT" : "Tat (Cho)") + "</b> | Khoa phim: <b id='st_lk'>" + String(khoaPhim ? "DANG KHOA" : "Mo") + "</b></p></div>";
  html += "<div class='card'><div class='lbl'>CHINH CHE DO NGAN LANH</div><div class='grid'>";
  html += "<button class='btn " + String(mucNhiet==1?"b-on":"b-off") + "' onclick=\"cmd('/set?m=1')\">MUC 1 (6&deg;C)</button>";
  html += "<button class='btn " + String(mucNhiet==2?"b-on":"b-off") + "' onclick=\"cmd('/set?m=2')\">MUC 2 (5&deg;C)</button>";
  html += "<button class='btn " + String(mucNhiet==3?"b-on":"b-off") + "' onclick=\"cmd('/set?m=3')\">MUC 3 (4&deg;C)</button>";
  html += "<button class='btn " + String(mucNhiet==4?"b-sup":"b-off") + "' onclick=\"cmd('/set?m=4')\">SUPER TANG TOC</button>";
  html += "</div><button class='btn b-lock' onclick=\"cmd('/lock')\">KHOA / MO KHOA PHIM (SW1)</button>";
  html += "<button class='btn b-off' onclick=\"cmd('/defrost?on=" + String(dangXaDa ? "0" : "1") + "')\">" + String(dangXaDa ? "TAT XA DA NGAY" : "BAT TEST XA DA") + "</button></div>";
  html += "<div class='card'><div class='lbl'>CAU HINH WIFI & GUI DU LIEU ONLINE</div>";
  html += "<form action='/save' method='POST'>";
  html += "<input name='ssid' placeholder='Ten WiFi nha' value='" + wifiSSID + "'>";
  html += "<input name='pass' type='password' placeholder='Mat khau WiFi' value='" + wifiPASS + "'>";
  html += "<input name='url' placeholder='Link Webhook / ThingSpeak (tuy chon)' value='" + cloudUrl + "'>";
  html += "<button class='btn b-on' type='submit'>LUU CAU HINH & KHOI DONG LAI</button></form></div>";
  html += "<script>function cmd(u){fetch(u).then(()=>location.reload());}";
  html += "setInterval(()=>{fetch('/data').then(r=>r.json()).then(d=>{";
  html += "document.getElementById('da').innerHTML=d.da+' &deg;C';";
  html += "document.getElementById('mat').innerHTML=d.mat+' &deg;C';";
  html += "document.getElementById('xd').innerHTML=d.xd+' &deg;C';";
  html += "document.getElementById('mt').innerHTML=d.mt+' &deg;C';";
  html += "document.getElementById('loc').innerText=d.loc+'%';";
  html += "document.getElementById('quat').innerText=d.quat;";
  html += "document.getElementById('err').innerText=d.err;";
  html += "});},2000);</script></body></html>";
  server.send(200, "text/html", html);
}

void handleData() {
  String qTxt = (cheDoQuat == 2) ? "100% Tai cao" : (cheDoQuat == 1 ? "Ha tai tiet kiem" : "Nghi");
  String json = "{\"da\":" + String(tNganDa, 1) + ",\"mat\":" + String(tNganMat, 1) +
                ",\"xd\":" + String(tXaDa, 1) + ",\"mt\":" + String(tMoiTruong, 1) +
                ",\"loc\":" + String(tocDoLocHienTai) + ",\"quat\":\"" + qTxt +
                "\",\"err\":\"" + trangThaiLoi + "\"}";
  server.send(200, "application/json", json);
}
void setup() {
  dieuKhienXaDa(false); // Khoa cung chan G13 ngay tuc khac luc moi cap dien!
  pinMode(PIN_RL_DU_PHONG, OUTPUT); digitalWrite(PIN_RL_DU_PHONG, HIGH);
  pinMode(PIN_RL_QUAT, OUTPUT);     digitalWrite(PIN_RL_QUAT, HIGH);

  prefs.begin("toshiba", false);
  mucNhiet = prefs.getInt("muc", 3);
  if (mucNhiet < 1 || mucNhiet > 4) mucNhiet = 3;
  khoaPhim = prefs.getBool("lock", false);
  wifiSSID = prefs.getString("ssid", "");
  wifiPASS = prefs.getString("pass", "");
  cloudUrl = prefs.getString("url", "");

  pinMode(PIN_NUT_SW1, INPUT_PULLUP);
  pinMode(PIN_LED1, OUTPUT); digitalWrite(PIN_LED1, HIGH);
  pinMode(PIN_LED2, OUTPUT); digitalWrite(PIN_LED2, HIGH);
  pinMode(PIN_LED3, OUTPUT); digitalWrite(PIN_LED3, HIGH);
  pinMode(PIN_LED4, OUTPUT); digitalWrite(PIN_LED4, HIGH);

  ledcAttach(PIN_PWM_BLOCK, 100, 8);
  ledcWrite(PIN_PWM_BLOCK, 0);

  digitalWrite(PIN_LED1, LOW); delay(400); digitalWrite(PIN_LED1, HIGH);
  digitalWrite(PIN_LED2, LOW); delay(400); digitalWrite(PIN_LED2, HIGH);
  digitalWrite(PIN_LED3, LOW); delay(400); digitalWrite(PIN_LED3, HIGH);
  digitalWrite(PIN_LED4, LOW); delay(400); digitalWrite(PIN_LED4, HIGH);
  capNhatLedBoPhim();

  if (wifiSSID.length() > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSSID.c_str(), wifiPASS.c_str());
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
      delay(200);
    }
  }
  if (WiFi.status() != WL_CONNECTED) {
    apMode = true;
    WiFi.mode(WIFI_AP);
    WiFi.softAP("TOSHIBA-SMART-SETUP");
    dnsServer.start(53, "*", WiFi.softAPIP());
  } else {
    MDNS.begin("toshiba");
  }

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/set", []() {
    if (server.hasArg("m")) {
      int m = server.arg("m").toInt();
      if (m >= 1 && m <= 4) {
        mucNhiet = m;
        if (mucNhiet == 4) batDauSuper = millis();
        prefs.putInt("muc", mucNhiet);
        capNhatLedBoPhim();
      }
    }
    server.send(200, "text/plain", "OK");
  });
  server.on("/lock", []() {
    khoaPhim = !khoaPhim;
    prefs.putBool("lock", khoaPhim);
    nhayLedXacNhan();
    server.send(200, "text/plain", "OK");
  });
  server.on("/defrost", []() {
    if (server.hasArg("on") && server.arg("on") == "1") {
      dangXaDa = true;
      batDauXaDa = millis();
    } else {
      dangXaDa = false;
      dieuKhienXaDa(false);
    }
    server.send(200, "text/plain", "OK");
  });
  server.on("/save", []() {
    if (server.hasArg("ssid")) prefs.putString("ssid", server.arg("ssid"));
    if (server.hasArg("pass")) prefs.putString("pass", server.arg("pass"));
    if (server.hasArg("url"))  prefs.putString("url", server.arg("url"));
    server.send(200, "text/html", "<h3>Da luu! Dang khoi dong lai tu lanh...</h3>");
    delay(1000);
    ESP.restart();
  });
  server.onNotFound(handleRoot);
  server.begin();
}

void loop() {
  if (apMode) dnsServer.processNextRequest();
  server.handleClient();

  tXaDa      = docNhietDo(PIN_CB_XADA, 5000.0);
  tNganMat   = docNhietDo(PIN_CB_NGANMAT, 10000.0);
  tNganDa    = docNhietDo(PIN_CB_NGANDA, 2000.0);
  tMoiTruong = docNhietDo(PIN_CB_MOITRUONG, 2000.0);
  kiemTraLoiCamBien();

  if (mucNhiet == 4 && (millis() - batDauSuper > 7200000)) {
    mucNhiet = 3;
    prefs.putInt("muc", mucNhiet);
    capNhatLedBoPhim();
  }

  static unsigned long thoiDiemNhan = 0;
  static bool dangGiuNut = false;
  static bool daXuLyGiu = false;

  if (digitalRead(PIN_NUT_SW1) == LOW) {
    if (!dangGiuNut) {
      dangGiuNut = true;
      daXuLyGiu = false;
      thoiDiemNhan = millis();
    } else if (!daXuLyGiu && (millis() - thoiDiemNhan >= 3000)) {
      daXuLyGiu = true;
      khoaPhim = !khoaPhim;
      prefs.putBool("lock", khoaPhim);
      nhayLedXacNhan();
    }
  } else {
    if (dangGiuNut && !daXuLyGiu && (millis() - thoiDiemNhan > 60)) {
      if (!khoaPhim) {
        mucNhiet = (mucNhiet % 4) + 1;
        if (mucNhiet == 4) batDauSuper = millis();
        prefs.putInt("muc", mucNhiet);
        capNhatLedBoPhim();
      } else {
        nhayLedXacNhan();
      }
    }
    dangGiuNut = false;
  }

  if (millis() - lastCloudPush > 900000) {
    lastCloudPush = millis();
    guiDuLieuOnline(trangThaiLoi != "BINH THUONG");
  }

  if (dangXaDa) {
    chayLoc(0);
    dieuKhienQuat(0);
    dieuKhienXaDa(true);

    if ((tXaDa > -50.0 && tXaDa >= 12.0) || (millis() - batDauXaDa > 1500000)) {
      dieuKhienXaDa(false);
      dangXaDa = false;
      giayChayLoc = 0;
      thoiDiemTatLoc = millis();
    }
  } else {
    dieuKhienXaDa(false);

    if (locDangChay && (millis() - lastSec >= 1000)) {
      giayChayLoc++;
      lastSec = millis();
      if (giayChayLoc >= 28800 && tXaDa > -50.0 && tXaDa < 2.0) {
        dangXaDa = true;
        batDauXaDa = millis();
      }
    }

    float buMoiTruong = (tMoiTruong > 32.0) ? 0.5 : 0.0;
    float nguongNgatMat = NGAT_MAT[mucNhiet] - buMoiTruong;
    float nguongNgatDa  = NGAT_DA[mucNhiet] - buMoiTruong;

    if (tNganMat > CHAY_MAT[mucNhiet] || tNganDa > nguongNgatDa + 2.5) {
      int tocDo = 55;
      int mucQuat = 1;

      if (mucNhiet == 4 || tNganMat > 8.0 || tNganDa > -12.0) {
        tocDo = 85;
        mucQuat = 2;
      } else if (tNganMat > nguongNgatMat + 1.5 || tNganDa > nguongNgatDa + 1.5) {
        tocDo = 70;
        mucQuat = 2;
      } else {
        tocDo = 55;
        mucQuat = 1;
      }
      chayLoc(tocDo);
      dieuKhienQuat(locDangChay ? mucQuat : 0);
    } else if (tNganMat <= nguongNgatMat && tNganDa <= nguongNgatDa) {
      chayLoc(0);
      dieuKhienQuat(0);
    }
  }
}
