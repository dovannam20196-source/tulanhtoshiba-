name: Build ESP32 Firmware
on: [push, workflow_dispatch]
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - name: Generate & Build ESP32
        run: |
          python3 -m pip install -U platformio
          mkdir -p src
          cat << 'EOF' > src/main.cpp
          #include <Arduino.h>
          #include <WiFi.h>
          #include <WebServer.h>
          #include <Update.h>
          #include <Preferences.h>
          #include <math.h>

          const char* AP_SSID = "TuLanh_Toshiba_Inverter";
          const char* AP_PASS = "88888888";

          #define PIN_LED1 4
          #define PIN_LED2 5
          #define PIN_NUT_SW1 18
          #define PIN_LED3 19
          #define PIN_LED4 21
          #define PIN_RL_XADA 13
          #define PIN_RL_BLOCK_PWR 14
          #define PIN_RL_QUAT 16
          #define PIN_RL_DEN 17
          #define PIN_CONGTAC_CUA 22
          #define PIN_HALL_QUAT 23
          #define PIN_PWM_BLOCK 25
          #define PIN_CB_XADA 32
          #define PIN_CB_NGANMAT 33
          #define PIN_CB_NGANDA 34
          #define PIN_CB_MOITRUONG 35

          const float NGAT_MAT[] = {0, 6.0, 5.0, 4.0, 3.0};
          const float CHAY_MAT[] = {0, 8.5, 7.5, 6.5, 5.5};
          const float NGAT_DA[]  = {0, -16.0, -18.0, -20.0, -22.0};

          float tXaDa = 0, tNganMat = 0, tNganDa = 0, tMoiTruong = 0;
          int mucNhiet = 2, tocDoLocPct = 0, fanRPM = 0;
          bool cheDoAuto = true, dangXaDa = false, locDangChay = false, quatDangChay = false, cuaMo = false;
          unsigned long tongGioChayLoc = 0, lastCheckLoc = 0, batDauXaDa = 0, thoiDiemTatLoc = 0, lastHallCalc = 0;
          volatile unsigned long xungHall = 0;

          WebServer server(80);
          Preferences prefs;

          void IRAM_ATTR ngatHall() { xungHall++; }

          float docNhietDo(int pin, float r25) {
            long tong = 0;
            for (int i = 0; i < 20; i++) { tong += analogRead(pin); delayMicroseconds(200); }
            float adc = tong / 20.0;
            if (adc < 50 || adc > 4040) return -99.9;
            float rNTC = 3600.0 * (adc / (4095.0 - adc));
            return (1.0 / (log(rNTC / r25) / 3950.0 + 1.0 / 298.15)) - 273.15;
          }

          void capNhatLed() {
            digitalWrite(PIN_LED1, mucNhiet == 1 ? HIGH : LOW);
            digitalWrite(PIN_LED2, mucNhiet == 2 ? HIGH : LOW);
            digitalWrite(PIN_LED3, mucNhiet == 3 ? HIGH : LOW);
            digitalWrite(PIN_LED4, mucNhiet == 4 ? HIGH : LOW);
          }

          void dieuKhienLoc(int pct, bool epTest) {
            tocDoLocPct = pct;
            if (pct > 0) {
              if (!epTest && !locDangChay && (millis() - thoiDiemTatLoc < 180000) && thoiDiemTatLoc != 0) return;
              locDangChay = true;
              digitalWrite(PIN_RL_BLOCK_PWR, LOW);
              ledcWrite(0, map(pct, 0, 100, 0, 255));
            } else {
              if (locDangChay) thoiDiemTatLoc = millis();
              locDangChay = false;
              ledcWrite(0, 0);
              digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
            }
          }

          void dieuKhienQuat(bool bat) {
            quatDangChay = bat;
            digitalWrite(PIN_RL_QUAT, bat ? LOW : HIGH);
          }

          String getWebPage() {
            String s = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
            s += "<style>body{font-family:sans-serif;background:#0f172a;color:#fff;padding:12px}.card{background:#1e293b;padding:12px;border-radius:10px;margin-bottom:10px}";
            s += ".grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}.box{background:#334155;padding:8px;border-radius:8px;text-align:center}.val{font-size:19px;font-weight:bold;color:#38bdf8}";
            s += "button{width:100%;padding:10px;border:none;border-radius:8px;font-weight:bold;color:#fff;background:#0284c7;margin-top:6px}.on{background:#16a34a}.off{background:#dc2626}.warn{background:#d97706}</style></head><body>";
            s += "<h3 style='text-align:center;margin:0 0 10px'>TU LANH TOSHIBA INVERTER</h3>";
            s += "<div class='card grid'><div class='box'>Ngan Lanh<div class='val' id='t2'>--</div></div><div class='box'>Khoang Da<div class='val' id='t3'>--</div></div>";
            s += "<div class='box'>Xa Da<div class='val' id='t1'>--</div></div><div class='box'>Moi Truong<div class='val' id='t4'>--</div></div></div>";
            s += "<div class='card'><div>Che do: <b id='st'>--</b> | Muc: <b id='muc'>--</b></div><div>Cua: <b id='cua'>--</b> | Quat: <b id='rpm'>--</b></div><div>Loc: <b id='loc'>--</b></div></div>";
            s += "<div class='card'><button onclick=\"cmd('muc',1)\">Doi Muc Lanh (1-4)</button><div class='grid'>";
            s += "<button class='on' onclick=\"cmd('auto',1)\">Chay Tu Dong</button><button class='warn' onclick=\"cmd('xada',1)\">Ep Xa Da</button>";
            s += "<button class='on' onclick=\"cmd('testfan',1)\">Bat Quat</button><button class='off' onclick=\"cmd('testfan',0)\">Tat Quat</button>";
            s += "<button class='on' onclick=\"cmd('testblock',80)\">Test Loc 80%</button><button class='off' onclick=\"cmd('testblock',0)\">Tat Loc</button>";
            s += "<button class='warn' onclick=\"cmd('testxada',1)\">Bat Xa Da</button><button class='off' onclick=\"cmd('testxada',0)\">Tat Xa Da</button></div>";
            s += "<button style='background:#475569' onclick=\"location.href='/update'\">Nap Firmware OTA</button></div>";
            s += "<script>function cmd(k,v){fetch('/cmd?'+k+'='+v).then(()=>load());}";
            s += "function load(){fetch('/data').then(r=>r.json()).then(d=>{t1.innerText=d.t1+' C';t2.innerText=d.t2+' C';t3.innerText=d.t3+' C';t4.innerText=d.t4+' C';";
            s += "st.innerText=d.xada?'XA DA':(d.auto?'TU DONG':'TEST TAY');muc.innerText='Muc '+d.muc;cua.innerText=d.cua?'MO (Den Sang)':'DONG';";
            s += "rpm.innerText=d.fan?('CHAY '+d.rpm+' RPM'):'DUNG';loc.innerText=d.loc>0?('CHAY '+d.loc+'%'):'NGAT';});}setInterval(load,1000);load();</script></body></html>";
            return s;
          }

          void setup() {
            prefs.begin("toshiba", false);
            mucNhiet = prefs.getInt("muc", 2);
            if (mucNhiet < 1 || mucNhiet > 4) mucNhiet = 2;
            pinMode(PIN_RL_XADA, OUTPUT); digitalWrite(PIN_RL_XADA, HIGH);
            pinMode(PIN_RL_BLOCK_PWR, OUTPUT); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
            pinMode(PIN_RL_QUAT, OUTPUT); digitalWrite(PIN_RL_QUAT, HIGH);
            pinMode(PIN_RL_DEN, OUTPUT); digitalWrite(PIN_RL_DEN, HIGH);
            pinMode(PIN_NUT_SW1, INPUT_PULLUP);
            pinMode(PIN_CONGTAC_CUA, INPUT_PULLUP);
            pinMode(PIN_LED1, OUTPUT); pinMode(PIN_LED2, OUTPUT); pinMode(PIN_LED3, OUTPUT); pinMode(PIN_LED4, OUTPUT);
            capNhatLed();
            ledcSetup(0, PWM_FREQ_BLOCK, PWM_RES);
            ledcAttachPin(PIN_PWM_BLOCK, 0);
            ledcWrite(0, 0);
            pinMode(PIN_HALL_QUAT, INPUT_PULLUP);
            attachInterrupt(digitalPinToInterrupt(PIN_HALL_QUAT), ngatHall, FALLING);
            WiFi.mode(WIFI_AP);
            WiFi.softAP(AP_SSID, AP_PASS);
            server.on("/", []() { server.send(200, "text/html", getWebPage()); });
            server.on("/data", []() {
              String j = "{\"t1\":" + String(tXaDa,1) + ",\"t2\":" + String(tNganMat,1) + ",\"t3\":" + String(tNganDa,1) + ",\"t4\":" + String(tMoiTruong,1) + ",\"xada\":" + String(dangXaDa?1:0) + ",\"auto\":" + String(cheDoAuto?1:0) + ",\"muc\":" + String(mucNhiet) + ",\"cua\":" + String(cuaMo?1:0) + ",\"fan\":" + String(quatDangChay?1:0) + ",\"rpm\":" + String(fanRPM) + ",\"loc\":" + String(tocDoLocPct) + "}";
              server.send(200, "application/json", j);
            });
            server.on("/cmd", []() {
              if (server.hasArg("muc")) { mucNhiet = (mucNhiet % 4) + 1; prefs.putInt("muc", mucNhiet); capNhatLed(); }
              if (server.hasArg("auto")) { cheDoAuto = true; dangXaDa = false; digitalWrite(PIN_RL_XADA, HIGH); }
              if (server.hasArg("xada")) { cheDoAuto = true; dangXaDa = true; batDauXaDa = millis(); dieuKhienLoc(0, false); dieuKhienQuat(false); digitalWrite(PIN_RL_XADA, LOW); }
              if (server.hasArg("testfan")) { cheDoAuto = false; dieuKhienQuat(server.arg("testfan").toInt() == 1); }
              if (server.hasArg("testblock")) { cheDoAuto = false; dieuKhienLoc(server.arg("testblock").toInt(), true); }
              if (server.hasArg("testxada")) { cheDoAuto = false; dangXaDa = (server.arg("testxada").toInt() == 1); digitalWrite(PIN_RL_XADA, dangXaDa ? LOW : HIGH); }
              server.send(200, "text/plain", "OK");
            });
            server.on("/update", HTTP_GET, []() { server.send(200, "text/html", "<form method='POST' action='/update' enctype='multipart/form-data'><input type='file' name='update'><button type='submit'>Nap OTA</button></form>"); });
            server.on("/update", HTTP_POST, []() { server.send(200, "text/plain", Update.hasError() ? "LOI" : "OK"); delay(500); ESP.restart(); }, []() {
              HTTPUpload& u = server.upload();
              if (u.status == UPLOAD_FILE_START) Update.begin(UPDATE_SIZE_UNKNOWN);
              else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
              else if (u.status == UPLOAD_FILE_END) Update.end(true);
            });
            server.begin();
          }

          void loop() {
            server.handleClient();
            tXaDa = docNhietDo(PIN_CB_XADA, 5000.0);
            tNganMat = docNhietDo(PIN_CB_NGANMAT, 10000.0);
            tNganDa = docNhietDo(PIN_CB_NGANDA, 2000.0);
            tMoiTruong = docNhietDo(PIN_CB_MOITRUONG, 2000.0);
            static unsigned long lastBtn = 0;
