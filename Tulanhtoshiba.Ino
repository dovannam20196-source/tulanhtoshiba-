#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include <math.h>

const char* AP_SSID = "TuLanh_Toshiba_Inverter";
const char* AP_PASS = "88888888";

#define PIN_LED1         4
#define PIN_LED2         5
#define PIN_NUT_SW1      18
#define PIN_LED3         19
#define PIN_LED4         21

#define PIN_RL_XADA      13
#define PIN_RL_BLOCK_PWR 14
#define PIN_RL_QUAT      16
#define PIN_RL_DEN       17

#define PIN_CONGTAC_CUA  22
#define PIN_HALL_QUAT    23
#define PIN_PWM_BLOCK    25

#define PIN_CB_XADA      32
#define PIN_CB_NGANMAT   33
#define PIN_CB_NGANDA    34
#define PIN_CB_MOITRUONG 35

const float R_PULLUP = 3600.0;
const int PWM_FREQ_BLOCK = 1000;
const int PWM_RES        = 8;

const float NGAT_MAT[] = {0, 6.0, 5.0, 4.0, 3.0};
const float CHAY_MAT[] = {0, 8.5, 7.5, 6.5, 5.5};
const float NGAT_DA[]  = {0, -16.0, -18.0, -20.0, -22.0};

float tXaDa = 0, tNganMat = 0, tNganDa = 0, tMoiTruong = 0;
int mucNhiet = 2;
bool cheDoAuto = true;
bool dangXaDa = false;
bool locDangChay = false;
bool quatDangChay = false;
bool cuaMo = false;
int tocDoLocPct = 0;

unsigned long tongGioChayLoc = 0;
unsigned long lastCheckLoc = 0;
unsigned long batDauXaDa = 0;
unsigned long thoiDiemTatLoc = 0;

volatile unsigned long xungHall = 0;
int fanRPM = 0;
unsigned long lastHallCalc = 0;

WebServer server(80);
Preferences prefs;

void IRAM_ATTR ngatHall() { xungHall++; }

float docNhietDo(int pin, float r25, float beta) {
  long tongADC = 0;
  for (int i = 0; i < 20; i++) {
    tongADC += analogRead(pin);
    delayMicroseconds(200);
  }
  float adc = tongADC / 20.0;
  if (adc < 50 || adc > 4040) return -99.9;
  float rNTC = R_PULLUP * (adc / (4095.0 - adc));
  float steinhart = log(rNTC / r25) / beta + 1.0 / (25.0 + 273.15);
  return (1.0 / steinhart) - 273.15;
}

void capNhatLedBoPhim() {
  digitalWrite(PIN_LED1, mucNhiet == 1 ? HIGH : LOW);
  digitalWrite(PIN_LED2, mucNhiet == 2 ? HIGH : LOW);
  digitalWrite(PIN_LED3, mucNhiet == 3 ? HIGH : LOW);
  digitalWrite(PIN_LED4, mucNhiet == 4 ? HIGH : LOW);
}

void dieuKhienLoc(int pct, bool epChayTest = false) {
  tocDoLocPct = pct;
  if (pct > 0) {
    if (!epChayTest && !locDangChay && (millis() - thoiDiemTatLoc < 180000) && thoiDiemTatLoc != 0) return;
    locDangChay = true;
    digitalWrite(PIN_RL_BLOCK_PWR, LOW);
    ledcWrite(PIN_PWM_BLOCK, map(pct, 0, 100, 0, 255));
  } else {
    if (locDangChay) thoiDiemTatLoc = millis();
    locDangChay = false;
    ledcWrite(PIN_PWM_BLOCK, 0);
    digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  }
}

void dieuKhienQuat(bool bat) {
  quatDangChay = bat;
  digitalWrite(PIN_RL_QUAT, bat ? LOW : HIGH);
}

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="vi"><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tu Lanh Toshiba ESP32</title>
<style>
  body{font-family:sans-serif;background:#0f172a;color:#fff;margin:0;padding:12px}
  .card{background:#1e293b;padding:12px;border-radius:12px;margin-bottom:10px}
  .grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
  .box{background:#334155;padding:10px;border-radius:8px;text-align:center}
  .val{font-size:20px;font-weight:bold;color:#38bdf8;margin-top:4px}
  button{width:100%;padding:11px;border:none;border-radius:8px;font-size:14px;font-weight:bold;color:#fff;background:#0284c7;margin-top:6px}
  .on{background:#16a34a} .off{background:#dc2626} .warn{background:#d97706}
</style></head><body>
  <h3 style="text-align:center;margin:0 0 10px 0;">TU LANH TOSHIBA INVERTER</h3>
  <div class="card grid">
    <div class="box">Ngan Lanh (10k)<div class="val" id="t2">--</div></div>
    <div class="box">Khoang Da (2k)<div class="val" id="t3">--</div></div>
    <div class="box">Xa Da (5k)<div class="val" id="t1">--</div></div>
    <div class="box">Moi Truong (2k)<div class="val" id="t4">--</div></div>
  </div>
  <div class="card">
    <div>Che do: <b id="st" style="color:#4ade80;">--</b> | Muc lanh: <b id="muc">--</b></div>
    <div style="margin-top:6px;">Cua tu: <b id="cua">--</b> | Quat: <b id="rpm">--</b></div>
    <div style="margin-top:6px;">Loc Inverter: <b id="loc">--</b></div>
  </div>
  <div class="card">
    <b>Dieu Khien Chinh:</b>
    <button onclick="cmd('muc',1)">Doi Muc Lanh (1 -> 4)</button>
    <div class="grid">
      <button class="on" onclick="cmd('auto',1)">Chay Tu Dong (Auto)</button>
      <button class="warn" onclick="cmd('xada',1)">Ep Xa Da (Auto)</button>
    </div>
  </div>
  <div class="card">
    <b>Test Tung Thiet Bi (Che Do Tay):</b>
    <div class="grid">
      <button class="on" onclick="cmd('testfan',1)">Bat Quat (IN3)</button>
      <button class="off" onclick="cmd('testfan',0)">Tat Quat</button>
      <button class="on" onclick="cmd('testblock',80)">Test Loc 80% (IN2)</button>
      <button class="off" onclick="cmd('testblock',0)">Tat Loc</button>
      <button class="warn" onclick="cmd('testxada',1)">Test Xa Da (IN1)</button>
      <button class="off" onclick="cmd('testxada',0)">Tat Xa Da</button>
    </div>
    <button style="background:#475569;margin-top:10px;" onclick="location.href='/update'">Cap Nhat Firmware Qua Wi-Fi (OTA)</button>
  </div>
<script>
  function cmd(k,v){ fetch('/cmd?'+k+'='+v).then(()=>load()); }
  function load(){
    fetch('/data').then(r=>r.json()).then(d=>{
      document.getElementById('t1').innerText = d.t1 + ' C';
      document.getElementById('t2').innerText = d.t2 + ' C';
      document.getElementById('t3').innerText = d.t3 + ' C';
      document.getElementById('t4').innerText = d.t4 + ' C';
      document.getElementById('st').innerText = d.xada ? 'DANG XA DA' : (d.auto ? 'TU DONG' : 'TEST TAY');
      document.getElementById('muc').innerText = 'Muc ' + d.muc + ' (' + d.target + 'C)';
      document.getElementById('cua').innerText = d.cua ? 'DANG MO (Den Sang)' : 'DA DONG';
      document.getElementById('rpm').innerText = d.fan ? ('CHAY (' + d.rpm + ' RPM)') : 'DUNG';
      document.getElementById('loc').innerText = d.loc > 0 ? ('CHAY ' + d.loc + '%') : 'NGAT';
    });
  }
  setInterval(load, 1000); load();
</script></body></html>
)rawliteral";

void setup() {
  Serial.begin(115200);
  prefs.begin("toshiba", false);
  mucNhiet = prefs.getInt("muc", 2);
  if (mucNhiet < 1 || mucNhiet > 4) mucNhiet = 2;

  pinMode(PIN_RL_XADA, OUTPUT);      digitalWrite(PIN_RL_XADA, HIGH);
  pinMode(PIN_RL_BLOCK_PWR, OUTPUT); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  pinMode(PIN_RL_QUAT, OUTPUT);      digitalWrite(PIN_RL_QUAT, HIGH);
  pinMode(PIN_RL_DEN, OUTPUT);       digitalWrite(PIN_RL_DEN, HIGH);

  pinMode(PIN_NUT_SW1, INPUT_PULLUP);
  pinMode(PIN_CONGTAC_CUA, INPUT_PULLUP);
  pinMode(PIN_LED1, OUTPUT); pinMode(PIN_LED2, OUTPUT);
  pinMode(PIN_LED3, OUTPUT); pinMode(PIN_LED4, OUTPUT);
  capNhatLedBoPhim();

  ledcAttach(PIN_PWM_BLOCK, PWM_FREQ_BLOCK, PWM_RES);
  ledcWrite(PIN_PWM_BLOCK, 0);

  pinMode(PIN_HALL_QUAT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_HALL_QUAT), ngatHall, FALLING);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  server.on("/", []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/data", []() {
    String json = "{\"t1\":" + String(tXaDa,1) + ",\"t2\":" + String(tNganMat,1) +
                  ",\"t3\":" + String(tNganDa,1) + ",\"t4\":" + String(tMoiTruong,1) +
                  ",\"xada\":" + String(dangXaDa?1:0) + ",\"auto\":" + String(cheDoAuto?1:0) +
                  ",\"muc\":" + String(mucNhiet) + ",\"target\":" + String(NGAT_MAT[mucNhiet],1) +
                  ",\"cua\":" + String(cuaMo?1:0) + ",\"fan\":" + String(quatDangChay?1:0) +
                  ",\"rpm\":" + String(fanRPM) + ",\"loc\":" + String(tocDoLocPct) + "}";
    server.send(200, "application/json", json);
  });

  server.on("/cmd", []() {
    if (server.hasArg("muc")) {
      mucNhiet = (mucNhiet % 4) + 1;
      prefs.putInt("muc", mucNhiet);
      capNhatLedBoPhim();
    }
    if (server.hasArg("auto")) {
      cheDoAuto = true;
      dangXaDa = false;
      digitalWrite(PIN_RL_XADA, HIGH);
    }
    if (server.hasArg("xada")) {
      cheDoAuto = true;
      dangXaDa = true;
      batDauXaDa = millis();
      dieuKhienLoc(0);
      dieuKhienQuat(false);
      digitalWrite(PIN_RL_XADA, LOW);
    }
    if (server.hasArg("testfan")) {
      cheDoAuto = false;
      dieuKhienQuat(server.arg("testfan").toInt() == 1);
    }
    if (server.hasArg("testblock")) {
      cheDoAuto = false;
      dieuKhienLoc(server.arg("testblock").toInt(), true);
    }
    if (server.hasArg("testxada")) {
      cheDoAuto = false;
      dangXaDa = (server.arg("testxada").toInt() == 1);
      digitalWrite(PIN_RL_XADA, dangXaDa ? LOW : HIGH);
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/update", HTTP_GET, []() {
    server.send(200, "text/html", "<body style='background:#0f172a;color:#fff;font-family:sans-serif;padding:20px'><h3>NAP FIRMWARE OTA</h3><form method='POST' action='/update' enctype='multipart/form-data'><input type='file' name='update' style='margin:15px 0'><br><button type='submit' style='padding:12px 24px;background:#16a34a;color:#fff;border:none;border-radius:8px;font-size:16px'>Bat Dau Nap</button></form></body>");
  });
  server.on("/update", HTTP_POST, []() {
    server.send(200, "text/plain", (Update.hasError()) ? "LOI NAP!" : "THANH CONG! DANG KHOI DONG LAI...");
    delay(500);
    ESP.restart();
  }, []() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
    else if (upload.status == UPLOAD_FILE_WRITE) Update.write(upload.buf, upload.currentSize);
    else if (upload.status == UPLOAD_FILE_END) Update.end(true);
  });

  server.begin();
}

void loop() {
  server.handleClient();

  tXaDa      = docNhietDo(PIN_CB_XADA, 5000.0, 3950.0);
  tNganMat   = docNhietDo(PIN_CB_NGANMAT, 10000.0, 3950.0);
  tNganDa    = docNhietDo(PIN_CB_NGANDA, 2000.0, 3950.0);
  tMoiTruong = docNhietDo(PIN_CB_MOITRUONG, 2000.0, 3950.0);

