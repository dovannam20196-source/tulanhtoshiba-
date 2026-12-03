#include <Arduino.h>
#include <Preferences.h>
#include <math.h>

// 1. So do chan Bo phim KB-5150 chuan theo mach in (Transistor Q1-Q4 -> HIGH = Sang, Day Tim SW1 = HIGH)
#define PIN_LED1         4    // Day Hong  -> Q4 -> LED1 (Muc 1)
#define PIN_LED2         5    // Day Vang  -> Q3 -> LED2 (Muc 2)
#define PIN_LED3         21   // Day Xanh  -> Q2 -> LED3 (Muc 3)
#define PIN_LED4         19   // Day Do    -> Q1 -> LED4 (Muc 4 - Da chuyen sang P19)
#define PIN_NUT_SW1      18   // Day Tim   -> Nut SW1 dong +5V (Da chuyen sang P18 qua chia ap 3.6k)

// 2. Cum Relay 4 kenh (Kich LOW = Dong tiep diem NO)
#define PIN_RL_XADA      13   // IN1: Thanh say xa da 220V
#define PIN_RL_BLOCK_PWR 14   // IN2: Cap nguon 220V bo cong suat loc
#define PIN_RL_QUAT      16   // IN3: Quat dan lanh
// Kenh 4 (IN4) da dau thang cong tac cua bat den khoang

// 3. Cum PWM Loc Inverter & 4 Cam bien NTC
#define PIN_PWM_BLOCK    25   // Xung PWM 1kHz dieu toc sang bo cong suat loc
#define PIN_CB_XADA      32   // Cam bien Xa da (5k)
#define PIN_CB_NGANMAT   33   // Cam bien Ngan lanh (10k)
#define PIN_CB_NGANDA    34   // Cam bien Khoang da (2k)
#define PIN_CB_MOITRUONG 35   // Cam bien Moi truong (2k)

// Nguong nhiet do theo 4 muc lanh (Muc 1 -> Muc 4)
const float NGAT_MAT[] = {0, 6.0, 5.0, 4.0, 3.0};
const float CHAY_MAT[] = {0, 8.5, 7.5, 6.5, 5.5};
const float NGAT_DA[]  = {0, -16.0, -18.0, -20.0, -22.0};

int mucNhiet = 2;
bool khoaPhim = false;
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

// Kich HIGH = Sang duy nhat 1 bong dang chon, LOW = Tat 3 bong con lai
void capNhatLedBoPhim() {
  digitalWrite(PIN_LED1, mucNhiet == 1 ? HIGH : LOW);
  digitalWrite(PIN_LED2, mucNhiet == 2 ? HIGH : LOW);
  digitalWrite(PIN_LED3, mucNhiet == 3 ? HIGH : LOW);
  digitalWrite(PIN_LED4, mucNhiet == 4 ? HIGH : LOW);
}

// Nhay 3 lan bong dang chon de bao hieu Khoa / Mo khoa phim
void nhayBaoKhoa() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_LED1, LOW);
    digitalWrite(PIN_LED2, LOW);
    digitalWrite(PIN_LED3, LOW);
    digitalWrite(PIN_LED4, LOW);
    delay(150);
    capNhatLedBoPhim();
    delay(150);
  }
}

void chayLoc(int pct) {
  if (pct > 0) {
    if (!locDangChay && daChayLanDau && (millis() - thoiDiemTatLoc < 180000)) {
      return;
    }
    locDangChay = true;
    daChayLanDau = true;
    digitalWrite(PIN_RL_BLOCK_PWR, LOW);
    ledcWrite(PIN_PWM_BLOCK, map(pct, 0, 100, 0, 255));
  } else {
    if (locDangChay) thoiDiemTatLoc = millis();
    locDangChay = false;
    ledcWrite(PIN_PWM_BLOCK, 0);
    digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  }
}

void chayQuat(bool bat) {
  digitalWrite(PIN_RL_QUAT, bat ? LOW : HIGH);
}

void setup() {
  prefs.begin("toshiba", false);
  mucNhiet = prefs.getInt("muc", 2);
  if (mucNhiet < 1 || mucNhiet > 4) mucNhiet = 2;
  khoaPhim = prefs.getBool("lock", false);

  pinMode(PIN_RL_XADA, OUTPUT);      digitalWrite(PIN_RL_XADA, HIGH);
  pinMode(PIN_RL_BLOCK_PWR, OUTPUT); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  pinMode(PIN_RL_QUAT, OUTPUT);      digitalWrite(PIN_RL_QUAT, HIGH);

  // Chan P18 (Day Tim) co tro 3.6k keo xuong GND ben ngoai, bam nut se len HIGH
  pinMode(PIN_NUT_SW1, INPUT);
  pinMode(PIN_LED1, OUTPUT); digitalWrite(PIN_LED1, LOW);
  pinMode(PIN_LED2, OUTPUT); digitalWrite(PIN_LED2, LOW);
  pinMode(PIN_LED3, OUTPUT); digitalWrite(PIN_LED3, LOW);
  pinMode(PIN_LED4, OUTPUT); digitalWrite(PIN_LED4, LOW);

  ledcAttach(PIN_PWM_BLOCK, 1000, 8);
  ledcWrite(PIN_PWM_BLOCK, 0);

  // Test khoi dong 4 giay: Quet sang tung bong LED1 -> LED2 -> LED3 -> LED4 & dong thu 3 Relay
  digitalWrite(PIN_LED1, HIGH); digitalWrite(PIN_RL_XADA, LOW);
  delay(1000);
  digitalWrite(PIN_LED1, LOW);  digitalWrite(PIN_RL_XADA, HIGH);

  digitalWrite(PIN_LED2, HIGH); digitalWrite(PIN_RL_BLOCK_PWR, LOW);
  delay(1000);
  digitalWrite(PIN_LED2, LOW);  digitalWrite(PIN_RL_BLOCK_PWR, HIGH);

  digitalWrite(PIN_LED3, HIGH); digitalWrite(PIN_RL_QUAT, LOW);
  delay(1000);
  digitalWrite(PIN_LED3, LOW);  digitalWrite(PIN_RL_QUAT, HIGH);

  digitalWrite(PIN_LED4, HIGH);
  delay(1000);
  digitalWrite(PIN_LED4, LOW);

  capNhatLedBoPhim();
}

void loop() {
  float tXaDa    = docNhietDo(PIN_CB_XADA, 5000.0);
  float tNganMat = docNhietDo(PIN_CB_NGANMAT, 10000.0);
  float tNganDa  = docNhietDo(PIN_CB_NGANDA, 2000.0);

  // Xu ly nut nhan SW1 (P18 - Day Tim): Bam = HIGH (nha nhanh doi muc 1->4, giu 3s Khoa/Mo khoa)
  static unsigned long thoiDiemNhan = 0;
  static bool dangGiuNut = false;
  static bool daXuLyGiu = false;

  if (digitalRead(PIN_NUT_SW1) == HIGH) {
    if (!dangGiuNut) {
      dangGiuNut = true;
      thoiDiemNhan = millis();
      daXuLyGiu = false;
    } else if (!daXuLyGiu && (millis() - thoiDiemNhan >= 3000)) {
      daXuLyGiu = true;
      khoaPhim = !khoaPhim;
      prefs.putBool("lock", khoaPhim);
      nhayBaoKhoa();
    }
  } else {
    if (dangGiuNut && !daXuLyGiu && (millis() - thoiDiemNhan > 60)) {
      if (!khoaPhim) {
        mucNhiet = (mucNhiet % 4) + 1;
        prefs.putInt("muc", mucNhiet);
        capNhatLedBoPhim();
      }
    }
    dangGiuNut = false;
  }

  // Chuong trinh Xa da & Lam lanh tu dong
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
      int tocDo = (tNganMat > CHAY_MAT[mucNhiet] + 3.0) ? 85 : 65;
      chayLoc(tocDo);
      chayQuat(true);
    } else if (tNganMat <= NGAT_MAT[mucNhiet] && tNganDa <= NGAT_DA[mucNhiet]) {
      chayLoc(0);
      chayQuat(false);
    }
  }
}
