#include <Arduino.h>
#include <Preferences.h>
#include <math.h>

// 1. Cum Bo phim 7 day (KB-5150)
#define PIN_LED1         4    // Day Hong (Muc 1)
#define PIN_LED2         5    // Day Vang (Muc 2)
#define PIN_NUT_SW1      18   // Day Do (Nut nhan doi muc 1 -> 4, giu 3s ep xa da)
#define PIN_LED3         19   // Day Tim (Muc 3)
#define PIN_LED4         21   // Day Xanh duong (Muc 4)

// 2. Cum Relay 4 kenh (Kich LOW = Dong tiep diem NO)
#define PIN_RL_XADA      13   // IN1: Thanh say xa da 220V
#define PIN_RL_BLOCK_PWR 14   // IN2: Nguon 220V bo cong suat loc
#define PIN_RL_QUAT      16   // IN3: Quat dan lanh
// Kênh 4 (IN4) dau thang voi cong tac cua tu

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

// Kich muc LOW = Sang 1 bong dang chon
void capNhatLedBoPhim() {
  digitalWrite(PIN_LED1, mucNhiet == 1 ? LOW : HIGH);
  digitalWrite(PIN_LED2, mucNhiet == 2 ? LOW : HIGH);
  digitalWrite(PIN_LED3, mucNhiet == 3 ? LOW : HIGH);
  digitalWrite(PIN_LED4, mucNhiet == 4 ? LOW : HIGH);
}

void chayLoc(int pct) {
  if (pct > 0) {
    // Bao ve tre 3 phut chong soc ap gas (bo qua o lan chay dau sau khi cap dien)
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

  pinMode(PIN_RL_XADA, OUTPUT);      digitalWrite(PIN_RL_XADA, HIGH);
  pinMode(PIN_RL_BLOCK_PWR, OUTPUT); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);
  pinMode(PIN_RL_QUAT, OUTPUT);      digitalWrite(PIN_RL_QUAT, HIGH);

  pinMode(PIN_NUT_SW1, INPUT_PULLUP);
  pinMode(PIN_LED1, OUTPUT); digitalWrite(PIN_LED1, HIGH);
  pinMode(PIN_LED2, OUTPUT); digitalWrite(PIN_LED2, HIGH);
  pinMode(PIN_LED3, OUTPUT); digitalWrite(PIN_LED3, HIGH);
  pinMode(PIN_LED4, OUTPUT); digitalWrite(PIN_LED4, HIGH);

  ledcAttach(PIN_PWM_BLOCK, 1000, 8);
  ledcWrite(PIN_PWM_BLOCK, 0);

  // =====================================================================
  // TEST KHOI DONG 5 GIAY: Quet 4 bong LED & dong thu lan luot 3 Relay
  // =====================================================================
  digitalWrite(PIN_LED1, LOW); digitalWrite(PIN_RL_XADA, LOW);
  delay(1000);
  digitalWrite(PIN_LED1, HIGH); digitalWrite(PIN_RL_XADA, HIGH);

  digitalWrite(PIN_LED2, LOW); digitalWrite(PIN_RL_BLOCK_PWR, LOW);
  delay(1000);
  digitalWrite(PIN_LED2, HIGH); digitalWrite(PIN_RL_BLOCK_PWR, HIGH);

  digitalWrite(PIN_LED3, LOW); digitalWrite(PIN_RL_QUAT, LOW);
  delay(1000);
  digitalWrite(PIN_LED3, HIGH); digitalWrite(PIN_RL_QUAT, HIGH);

  digitalWrite(PIN_LED4, LOW);
  delay(1000);
  digitalWrite(PIN_LED4, HIGH);

  capNhatLedBoPhim(); // Hien thi dung muc lanh da luu
}

void loop() {
  float tXaDa    = docNhietDo(PIN_CB_XADA, 5000.0);
  float tNganMat = docNhietDo(PIN_CB_NGANMAT, 10000.0);
  float tNganDa  = docNhietDo(PIN_CB_NGANDA, 2000.0);

  // 1. Xu ly nut nhan SW1 (G18): Bam nha doi muc 1->4, bam giu 3s ep xa da
  static unsigned long thoiDiemNhan = 0;
  static bool dangGiuNut = false;
  static bool daKichXaDa = false;

  if (digitalRead(PIN_NUT_SW1) == LOW) {
    if (!dangGiuNut) {
      dangGiuNut = true;
      thoiDiemNhan = millis();
      daKichXaDa = false;
    } else if (!daKichXaDa && (millis() - thoiDiemNhan >= 3000)) {
      daKichXaDa = true;
      dangXaDa = !dangXaDa; // Bat/Tat che do xa da cuong buc
      if (dangXaDa) {
        batDauXaDa = millis();
      } else {
        digitalWrite(PIN_RL_XADA, HIGH);
        capNhatLedBoPhim();
      }
    }
  } else {
    if (dangGiuNut && !daKichXaDa && (millis() - thoiDiemNhan > 50)) {
      // Bam nha nhanh -> Doi muc lanh
      mucNhiet = (mucNhiet % 4) + 1;
      prefs.putInt("muc", mucNhiet);
      if (!dangXaDa) capNhatLedBoPhim();
    }
    dangGiuNut = false;
  }

  // 2. Chuong trinh Xa da & Lam lanh tu dong
  if (dangXaDa) {
    chayLoc(0);
    chayQuat(false);
    digitalWrite(PIN_RL_XADA, LOW); // Dong Relay 1 say xa da

    // Chop nhay 4 den bo phim bao hieu dang xa da
    bool nhay = (millis() / 500) % 2 == 0;
    digitalWrite(PIN_LED1, nhay ? LOW : HIGH);
    digitalWrite(PIN_LED2, nhay ? LOW : HIGH);
    digitalWrite(PIN_LED3, nhay ? LOW : HIGH);
    digitalWrite(PIN_LED4, nhay ? LOW : HIGH);

    // Tu ngat xa da khi cam bien dat +12C hoac qua 25 phut
    if ((tXaDa > -50.0 && tXaDa >= 12.0) || (millis() - batDauXaDa > 1500000)) {
      digitalWrite(PIN_RL_XADA, HIGH);
      dangXaDa = false;
      giayChayLoc = 0;
      capNhatLedBoPhim();
    }
  } else {
    digitalWrite(PIN_RL_XADA, HIGH);

    // Tich luy 8 tieng chay loc (28800 giay) -> Tu dong xa da
    if (locDangChay && (millis() - lastSec >= 1000)) {
      giayChayLoc++;
      lastSec = millis();
      if (giayChayLoc >= 28800 && tXaDa > -50.0 && tXaDa < 2.0) {
        dangXaDa = true;
        batDauXaDa = millis();
      }
    }

    // Dieu khien Loc & Quat tu dong theo nhiet do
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
