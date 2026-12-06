  html += "</div><button class='b-full b-lock' onclick=\"postCmd('/lock')\">KHOA / MO KHOA PHIM (SW1)</button>";
  html += "<button id='b_xd' class='b-full b-xd' onclick=\"postCmd('/defrost')\">" + String(dangXaDa ? "DUNG XA DA NGAY" : "BAT TEST XA DA") + "</button></div>";

  html += "<div class='card'><div class='lbl' style='text-align:left'>Cau hinh WiFi & Canh bao Online</div>";
  html += "<form action='/save' method='POST'>";
  html += "<input name='ssid' placeholder='Ten WiFi nha khach' value='" + wifiSSID + "'>";
  html += "<input name='pass' type='password' placeholder='Mat khau WiFi' value='" + wifiPASS + "'>";
  html += "<input name='url' placeholder='Link Webhook / ThingSpeak (tuy chon)' value='" + cloudUrl + "'>";
  html += "<button class='b-full m-on' type='submit'>LUU & KHOI DONG LAI</button></form></div>";

  html += "<script>";
  html += "function postCmd(u){fetch(u,{method:'POST'}).then(()=>capNhat());}";
  html += "function capNhat(){fetch('/data').then(r=>r.json()).then(d=>{";
  html += "document.getElementById('da').innerHTML=d.da+'&deg;C';";
  html += "document.getElementById('mat').innerHTML=d.mat+'&deg;C';";
  html += "document.getElementById('xd').innerHTML=d.xd+'&deg;C';";
  html += "document.getElementById('mt').innerHTML=d.mt+'&deg;C';";
  html += "let b=document.getElementById('st_badge');b.innerText=d.err;b.className='badge '+(d.err=='HOAT DONG ON DINH'?'ok':'err');";
  html += "let vl=document.getElementById('v_loc');vl.innerText=d.loc>0?('CHAY '+d.loc+'%'):'NGAT NGHI';vl.className='tag '+(d.loc>0?'t-run':'t-off');";
  html += "let vq=document.getElementById('v_quat');vq.innerText=d.quat?'DANG QUAY':'DA TAT';vq.className='tag '+(d.quat?'t-run':'t-off');";
  html += "let vx=document.getElementById('v_xd');vx.innerText=d.xd_on?'DANG DOT':'TAT (CHO)';vx.className='tag '+(d.xd_on?'t-hot':'t-off');";
  html += "let vk=document.getElementById('v_lk');vk.innerText=d.lock?'DANG KHOA':'DANG MO';vk.className='tag '+(d.lock?'t-hot':'t-off');";
  html += "document.getElementById('v_time').innerText=d.mins+' / 480 phut';";
  html += "document.getElementById('b_xd').innerText=d.xd_on?'DUNG XA DA NGAY':'BAT TEST XA DA';";
  html += "for(let i=1;i<=4;i++){let btn=document.getElementById('b'+i);btn.className=(d.muc==i)?(i==4?'m-sup':'m-on'):'m-off';}";
  html += "});}setInterval(capNhat,2000);";
  html += "</script></body></html>";
  server.send(200, "text/html", html);
}

void handleData() {
  bool quatThucTe = (digitalRead(PIN_RL_QUAT) == LOW);
  bool xaDaThucTe = (digitalRead(PIN_RL_XADA) == LOW);
  String json = "{\"da\":" + String(tNganDa, 1) +
                ",\"mat\":" + String(tNganMat, 1) +
                ",\"xd\":" + String(tXaDa, 1) +
                ",\"mt\":" + String(tMoiTruong, 1) +
                ",\"loc\":" + String(tocDoLocHienTai) +
                ",\"quat\":" + String(quatThucTe ? "true" : "false") +
                ",\"xd_on\":" + String(xaDaThucTe ? "true" : "false") +
                ",\"lock\":" + String(khoaPhim ? "true" : "false") +
                ",\"muc\":" + String(mucNhiet) +
                ",\"mins\":" + String(giayChayLoc / 60) +
                ",\"err\":\"" + trangThaiLoi + "\"}";
  server.send(200, "application/json", json);
}

void setup() {
  dieuKhienXaDa(false);
  dieuKhienQuat(false);
  pinMode(PIN_RL_DU_PHONG, OUTPUT); digitalWrite(PIN_RL_DU_PHONG, HIGH);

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

  digitalWrite(PIN_LED1, LOW); delay(350); digitalWrite(PIN_LED1, HIGH);
  digitalWrite(PIN_LED2, LOW); delay(350); digitalWrite(PIN_LED2, HIGH);
  digitalWrite(PIN_LED3, LOW); delay(350); digitalWrite(PIN_LED3, HIGH);
  digitalWrite(PIN_LED4, LOW); delay(350); digitalWrite(PIN_LED4, HIGH);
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

  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/set", HTTP_POST, []() {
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
  server.on("/lock", HTTP_POST, []() {
    khoaPhim = !khoaPhim;
    prefs.putBool("lock", khoaPhim);
    nhayLedXacNhan();
    server.send(200, "text/plain", "OK");
  });
  server.on("/defrost", HTTP_POST, []() {
    dangXaDa = !dangXaDa;
    if (dangXaDa) {
      batDauXaDa = millis();
      chayLoc(0);
      dieuKhienQuat(false);
      dieuKhienXaDa(true);
    } else {
      dieuKhienXaDa(false);
    }
    server.send(200, "text/plain", "OK");
  });
  server.on("/save", HTTP_POST, []() {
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
    guiDuLieuOnline(trangThaiLoi != "HOAT DONG ON DINH");
  }

  if (dangXaDa) {
    chayLoc(0);
    dieuKhienQuat(false);
    dieuKhienXaDa(true);

    if ((tXaDa > -50.0 && tXaDa >= 12.0) || (millis() - batDauXaDa > 1500000)) {
        html += "</div><button class='b-full b-lock' onclick=\"postCmd('/lock')\">KHOA / MO KHOA PHIM (SW1)</button>";
  html += "<button id='b_xd' class='b-full b-xd' onclick=\"postCmd('/defrost')\">" + String(dangXaDa ? "DUNG XA DA NGAY" : "BAT TEST XA DA") + "</button></div>";

  html += "<div class='card'><div class='lbl' style='text-align:left'>Cau hinh WiFi & Canh bao Online</div>";
  html += "<form action='/save' method='POST'>";
  html += "<input name='ssid' placeholder='Ten WiFi nha khach' value='" + wifiSSID + "'>";
  html += "<input name='pass' type='password' placeholder='Mat khau WiFi' value='" + wifiPASS + "'>";
  html += "<input name='url' placeholder='Link Webhook / ThingSpeak (tuy chon)' value='" + cloudUrl + "'>";
  html += "<button class='b-full m-on' type='submit'>LUU & KHOI DONG LAI</button></form></div>";

  html += "<script>";
  html += "function postCmd(u){fetch(u,{method:'POST'}).then(()=>capNhat());}";
  html += "function capNhat(){fetch('/data').then(r=>r.json()).then(d=>{";
  html += "document.getElementById('da').innerHTML=d.da+'&deg;C';";
  html += "document.getElementById('mat').innerHTML=d.mat+'&deg;C';";
  html += "document.getElementById('xd').innerHTML=d.xd+'&deg;C';";
  html += "document.getElementById('mt').innerHTML=d.mt+'&deg;C';";
  html += "let b=document.getElementById('st_badge');b.innerText=d.err;b.className='badge '+(d.err=='HOAT DONG ON DINH'?'ok':'err');";
  html += "let vl=document.getElementById('v_loc');vl.innerText=d.loc>0?('CHAY '+d.loc+'%'):'NGAT NGHI';vl.className='tag '+(d.loc>0?'t-run':'t-off');";
  html += "let vq=document.getElementById('v_quat');vq.innerText=d.quat?'DANG QUAY':'DA TAT';vq.className='tag '+(d.quat?'t-run':'t-off');";
  html += "let vx=document.getElementById('v_xd');vx.innerText=d.xd_on?'DANG DOT':'TAT (CHO)';vx.className='tag '+(d.xd_on?'t-hot':'t-off');";
  html += "let vk=document.getElementById('v_lk');vk.innerText=d.lock?'DANG KHOA':'DANG MO';vk.className='tag '+(d.lock?'t-hot':'t-off');";
  html += "document.getElementById('v_time').innerText=d.mins+' / 480 phut';";
  html += "document.getElementById('b_xd').innerText=d.xd_on?'DUNG XA DA NGAY':'BAT TEST XA DA';";
  html += "for(let i=1;i<=4;i++){let btn=document.getElementById('b'+i);btn.className=(d.muc==i)?(i==4?'m-sup':'m-on'):'m-off';}";
  html += "});}setInterval(capNhat,2000);";
  html += "</script></body></html>";
  server.send(200, "text/html", html);
}

void handleData() {
  bool quatThucTe = (digitalRead(PIN_RL_QUAT) == LOW);
  bool xaDaThucTe = (digitalRead(PIN_RL_XADA) == LOW);
  String json = "{\"da\":" + String(tNganDa, 1) +
                ",\"mat\":" + String(tNganMat, 1) +
                ",\"xd\":" + String(tXaDa, 1) +
                ",\"mt\":" + String(tMoiTruong, 1) +
                ",\"loc\":" + String(tocDoLocHienTai) +
                ",\"quat\":" + String(quatThucTe ? "true" : "false") +
                ",\"xd_on\":" + String(xaDaThucTe ? "true" : "false") +
                ",\"lock\":" + String(khoaPhim ? "true" : "false") +
                ",\"muc\":" + String(mucNhiet) +
                ",\"mins\":" + String(giayChayLoc / 60) +
                ",\"err\":\"" + trangThaiLoi + "\"}";
  server.send(200, "application/json", json);
}
void setup() {
  dieuKhienXaDa(false);
  dieuKhienQuat(false);
  pinMode(PIN_RL_DU_PHONG, OUTPUT); digitalWrite(PIN_RL_DU_PHONG, HIGH);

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

  digitalWrite(PIN_LED1, LOW); delay(350); digitalWrite(PIN_LED1, HIGH);
  digitalWrite(PIN_LED2, LOW); delay(350); digitalWrite(PIN_LED2, HIGH);
  digitalWrite(PIN_LED3, LOW); delay(350); digitalWrite(PIN_LED3, HIGH);
  digitalWrite(PIN_LED4, LOW); delay(350); digitalWrite(PIN_LED4, HIGH);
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

  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/set", HTTP_POST, []() {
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
  server.on("/lock", HTTP_POST, []() {
    khoaPhim = !khoaPhim;
    prefs.putBool("lock", khoaPhim);
    nhayLedXacNhan();
    server.send(200, "text/plain", "OK");
  });
  server.on("/defrost", HTTP_POST, []() {
    dangXaDa = !dangXaDa;
    if (dangXaDa) {
      batDauXaDa = millis();
      chayLoc(0);
      dieuKhienQuat(false);
      dieuKhienXaDa(true);
    } else {
      dieuKhienXaDa(false);
    }
    server.send(200, "text/plain", "OK");
  });
  server.on("/save", HTTP_POST, []() {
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
    guiDuLieuOnline(trangThaiLoi != "HOAT DONG ON DINH");
  }

  if (dangXaDa) {
    chayLoc(0);
    dieuKhienQuat(false);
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
      if (mucNhiet == 4 || tNganMat > 8.0 || tNganDa > -12.0) {
        tocDo = 85;
      } else if (tNganMat > nguongNgatMat + 1.5 || tNganDa > nguongNgatDa + 1.5) {
        tocDo = 70;
      }
      chayLoc(tocDo);
      dieuKhienQuat(locDangChay);
    } else if (tNganMat <= nguongNgatMat && tNganDa <= nguongNgatDa) {
      chayLoc(0);
      dieuKhienQuat(false);
    }
  }
}
