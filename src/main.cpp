#include <Arduino.h>
#include <Preferences.h>
#include <math.h>

// 1. Bo phim KB-5150 (Day Nau cap 3.3V -> LOW = Sang 1 bong chon, HIGH = Tat 3 bong kia)
#define PIN_LED1         4    // Day Hong  -> LED1 (Muc 1: 6C mat / -16C da)
#define PIN_LED2         5    // Day Vang  -> LED2 (Muc 2: 5C mat / -18C da)
#define PIN_LED3         21   // Day Xanh  -> LED3 (Muc 3: 4C mat / -20C da)
#define PIN_LED4         19   // Day Do    -> LED4 (Muc 4: 3C mat / -22C da)
#define PIN_NUT_SW1      17   // Day Tim   -> Nut SW1 o chan P17 (GPIO17)

// 2. Cum Relay 4 kenh (Kich LOW = Dong tiep diem NO)
#define PIN_RL_XADA      13   // IN1: Thanh say xa da 220V
#define PIN_RL_BLOCK_PWR 14   // IN2: Du phong (Bo cong suat cap 220V truc tiep)
#define PIN_RL_QUAT      16   // IN3: Quat dan lanh

// 3. Cum PWM Loc Inverter SVA51C23DAH (Noi thang G27 -> P+, GND -> P-, bo 2N2222)
#define PIN_PWM_BLOCK    27   // Chan G27 (GPIO27) noi thang vao P+ bo cong suat
#define PIN_CB_XADA      32   // Cam bien Xa da (5k)
#define PIN_CB_NGANMAT   33   // Cam bien Ngan lanh (10k)
#define PIN_CB_NGANDA    34   // Cam bien Khoang da (2k)
#define PIN_CB_MOITRUONG 35   // Cam bien Moi truong (2k)

const float NGAT_MAT[] = {0, 6.0, 5.0, 4.0, 3.0};
const float CHAY_MAT[] = {0, 8.5, 7.5, 6.5, 5.5};
const float NGAT_DA[]  = {0, -16.0, -18.0, -20.0, -22.0};

int mucNhiet = 3;
bool dangXaDa = false;
bool locDangChay = false;
bool daChayLanDau = false;

unsigned long giayChayLoc = 0;
unsigned long lastSec = 0;
unsigned long batDauXaDa = 0;
unsigned long thoiDiemTatLoc = 0;

Preferences prefs;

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

// Xuat xung thuan 100Hz truc tiep ra G27 (0 = Tat loc, toi da 85% de luon co nhip xung vuong)
void chayLoc(int pct) {
  if (pct > 0) {
    if (!locDangChay && daChayLanDau && (millis() - thoiDiemTatLoc < 180000)) {
      return;
    }
    if (pct > 85) pct = 85;
    locDangChay = true;
    daChayLanDau = true;
    digitalWrite(PIN_RL_BLOCK_PWR, LOW);
    int duty = map(pct, 0, 100, 0, 255);
    ledcWrite(PIN_PWM_BLOCK, duty); // Xung thuan 100Hz ra thang P+
  } else {
    if (locDangChay) thoiDiemTatLoc = millis();
    locDangChay = false;
    ledcWrite(PIN_PWM_BLOCK, 0); // 0V tat loc
    digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  }
}

void chayQuat(bool bat) {
  digitalWrite(PIN_RL_QUAT, bat ? LOW : HIGH);
}

void setup() {
  prefs.begin("toshiba", false);
  mucNhiet = prefs.getInt("muc", 3);
  if (mucNhiet < 1 || mucNhiet > 4) mucNhiet = 3;

  pinMode(PIN_RL_XADA, OUTPUT);      digitalWrite(PIN_RL_XADA, HIGH);
  pinMode(PIN_RL_BLOCK_PWR, OUTPUT); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  pinMode(PIN_RL_QUAT, OUTPUT);      digitalWrite(PIN_RL_QUAT, HIGH);

  pinMode(PIN_NUT_SW1, INPUT_PULLUP);
  pinMode(PIN_LED1, OUTPUT); digitalWrite(PIN_LED1, HIGH);
  pinMode(PIN_LED2, OUTPUT); digitalWrite(PIN_LED2, HIGH);
  pinMode(PIN_LED3, OUTPUT); digitalWrite(PIN_LED3, HIGH);
  pinMode(PIN_LED4, OUTPUT); digitalWrite(PIN_LED4, HIGH);

  // Tan so 100Hz chuan bo cong suat Beko / SVA51C23DAH, mac dinh 0V tat loc
  ledcAttach(PIN_PWM_BLOCK, 100, 8);
  ledcWrite(PIN_PWM_BLOCK, 0);

  // Test quet 4 bong luc moi cam dien (1 -> 2 -> 3 -> 4)
  digitalWrite(PIN_LED1, LOW);  digitalWrite(PIN_RL_XADA, LOW);
  delay(1000);
  digitalWrite(PIN_LED1, HIGH); digitalWrite(PIN_RL_XADA, HIGH);

  digitalWrite(PIN_LED2, LOW);  digitalWrite(PIN_RL_BLOCK_PWR, LOW);
  delay(1000);
  digitalWrite(PIN_LED2, HIGH); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);

  digitalWrite(PIN_LED3, LOW);  digitalWrite(PIN_RL_QUAT, LOW);
  delay(1000);
  digitalWrite(PIN_LED3, HIGH); digitalWrite(PIN_RL_QUAT, HIGH);

  digitalWrite(PIN_LED4, LOW);
  delay(1000);
  digitalWrite(PIN_LED4, HIGH);

  capNhatLedBoPhim();
}

void loop() {
  float tXaDa    = docNhietDo(PIN_CB_XADA, 5000.0);
  float tNganMat = docNhietDo(PIN_CB_NGANMAT, 10000.0);
  float tNganDa  = docNhietDo(PIN_CB_NGANDA, 2000.0);

  static unsigned long thoiDiemNhan = 0;
  static bool dangGiuNut = false;

  if (digitalRead(PIN_NUT_SW1) == LOW) {
    if (!dangGiuNut) {
      dangGiuNut = true;
      thoiDiemNhan = millis();
    }
  } else {
    if (dangGiuNut && (millis() - thoiDiemNhan > 60)) {
      mucNhiet = (mucNhiet % 4) + 1;
      prefs.putInt("muc", mucNhiet);
      capNhatLedBoPhim();
    }
    dangGiuNut = false;
  }

  if (dangXaDa) {
    chayLoc(0);
    chayQuat(false);
    digitalWrite(PIN_RL_XADA, LOW);

    if ((tXaDa > -50.0 && tXaDa >= 12.0) || (millis() - batDauXaDa > 1500000)) {
      digitalWrite(PIN_RL_XADA, HIGH);
      dangXaDa = false;
      giayChayLoc = 0;
    }
  } else {
    digitalWrite(PIN_RL_XADA, HIGH);

    if (locDangChay && (millis() - lastSec >= 1000)) {
      giayChayLoc++;
      lastSec = millis();
      if (giayChayLoc >= 28800 && tXaDa > -50.0 && tXaDa < 2.0) {
        dangXaDa = true;
        batDauXaDa = millis();
      }
    }

    if (tNganMat > CHAY_MAT[mucNhiet] || tNganDa > NGAT_DA[mucNhiet] + 2.5) {
      int tocDo = 65;
      if (tNganMat > 8.0 || tNganDa > -12.0) {
        tocDo = 85;
      } else if (tNganMat > CHAY_MAT[mucNhiet] + 2.5 || tNganDa > NGAT_DA[mucNhiet] + 5.0) {
        tocDo = 75;
      }
      chayLoc(tocDo);
      chayQuat(true);
    } else if (tNganMat <= NGAT_MAT[mucNhiet] && tNganDa <= NGAT_DA[mucNhiet]) {
      chayLoc(0);
      chayQuat(false);
    }
  }
}
