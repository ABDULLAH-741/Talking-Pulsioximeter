#include <Wire.h>
#include <U8g2lib.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "DFRobotDFPlayerMini.h"

U8G2_SH1106_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
MAX30105 particleSensor;

// ── DFPlayer ──
#define DF_RX 2  // D1
#define DF_TX 1  // D0
HardwareSerial dfSerial(1);
DFRobotDFPlayerMini dfPlayer;

// ── HR beat detection (unchanged) ──
const byte RATE_SIZE = 6;
byte  rates[RATE_SIZE];
byte  rateSpot = 0;
long  lastBeat = 0;
int   beatAvg  = 0;

// ── SpO2 (unchanged) ──
float n_spo2 = 0;

// ── State machine (unchanged) ──
#define MEASURE_DURATION 30000UL
enum State { WAIT_FINGER, COUNTING, SHOWING };
State state = WAIT_FINGER;

unsigned long countStart        = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastHeartBlink    = 0;
bool          heartVisible      = true;

// ── Voice state flags ──
bool voiceWelcomeDone   = false;
bool voicePlaceDone     = false;
bool voiceDetectedDone  = false;
bool voiceResultDone    = false;
State lastState         = SHOWING; // force first transition

// ─────────────────────────────────────────
//  Play file and wait
// ─────────────────────────────────────────
void playWait(int fileNum, int waitMs) {
  Serial.print("Playing: ");
  Serial.println(fileNum);
  dfPlayer.play(fileNum);
  delay(waitMs);
}

// ─────────────────────────────────────────
//  Speak number explicitly
//  1=8   2=9   3=10  4=11  5=12
//  6=13  7=14  8=15  9=16  10=17
//  11=18 12=19 13=20 14=21 15=22
//  16=23 17=24 18=25 19=26
//  20=27 30=28 40=29 50=30
//  60=31 70=32 80=33 90=34
//  100=35
// ─────────────────────────────────────────
void speakNumber(int n) {
  if (n <= 0)   return;
  if (n == 100) { playWait(35, 1000); return; }
  if (n == 1)   { playWait(8,  900);  return; }
  if (n == 2)   { playWait(9,  900);  return; }
  if (n == 3)   { playWait(10, 900);  return; }
  if (n == 4)   { playWait(11, 900);  return; }
  if (n == 5)   { playWait(12, 900);  return; }
  if (n == 6)   { playWait(13, 900);  return; }
  if (n == 7)   { playWait(14, 900);  return; }
  if (n == 8)   { playWait(15, 900);  return; }
  if (n == 9)   { playWait(16, 900);  return; }
  if (n == 10)  { playWait(17, 900);  return; }
  if (n == 11)  { playWait(18, 900);  return; }
  if (n == 12)  { playWait(19, 900);  return; }
  if (n == 13)  { playWait(20, 900);  return; }
  if (n == 14)  { playWait(21, 900);  return; }
  if (n == 15)  { playWait(22, 900);  return; }
  if (n == 16)  { playWait(23, 900);  return; }
  if (n == 17)  { playWait(24, 900);  return; }
  if (n == 18)  { playWait(25, 900);  return; }
  if (n == 19)  { playWait(26, 900);  return; }

  int tens = (n / 10) * 10;
  int ones = n % 10;

  if (tens == 20) playWait(27, 900);
  if (tens == 30) playWait(28, 900);
  if (tens == 40) playWait(29, 900);
  if (tens == 50) playWait(30, 900);
  if (tens == 60) playWait(31, 900);
  if (tens == 70) playWait(32, 900);
  if (tens == 80) playWait(33, 900);
  if (tens == 90) playWait(34, 900);

  if (ones == 1) playWait(8,  900);
  if (ones == 2) playWait(9,  900);
  if (ones == 3) playWait(10, 900);
  if (ones == 4) playWait(11, 900);
  if (ones == 5) playWait(12, 900);
  if (ones == 6) playWait(13, 900);
  if (ones == 7) playWait(14, 900);
  if (ones == 8) playWait(15, 900);
  if (ones == 9) playWait(16, 900);
}

// ─────────────────────────────────────────
//  Helpers (unchanged)
// ─────────────────────────────────────────
int secondsLeft() {
  unsigned long elapsed = millis() - countStart;
  if (elapsed >= MEASURE_DURATION) return 0;
  return (int)((MEASURE_DURATION - elapsed + 999) / 1000);
}

int progressPercent() {
  unsigned long elapsed = millis() - countStart;
  if (elapsed >= MEASURE_DURATION) return 100;
  return (int)(elapsed * 100UL / MEASURE_DURATION);
}

// ─────────────────────────────────────────
//  Reset sensor
// ─────────────────────────────────────────
void resetSensor() {
  beatAvg  = 0;
  n_spo2   = 0;
  rateSpot = 0;
  lastBeat = 0;
  for (byte x = 0; x < RATE_SIZE; x++) rates[x] = 0;
}

// ─────────────────────────────────────────
//  Display functions (ALL unchanged)
// ─────────────────────────────────────────
void showWelcome() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 12, "Welcome to");
    u8g2.drawStr(0, 26, "Talking Pulse");
    u8g2.drawStr(0, 40, "Oximeter");
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(20, 58, "For Friend (^_^)");
  } while (u8g2.nextPage());
}

void showPlaceFinger() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(10, 14, "No finger found!");
    u8g2.drawHLine(0, 18, 128);
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(14, 34, "Place your finger");
    u8g2.drawStr(18, 46, "on MAX30102 sensor");
    if (heartVisible) u8g2.drawStr(54, 60, "v v v");
  } while (u8g2.nextPage());
}

void showFingerDetected() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(20, 25, "Finger");
    u8g2.drawStr(15, 42, "Detected!");
  } while (u8g2.nextPage());
}

void showFingerNotDetected() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(5, 25, "Finger Not");
    u8g2.drawStr(5, 42, "Detected!");
  } while (u8g2.nextPage());
}

void showCountdown(int secLeft, int pct) {
  if (millis() - lastHeartBlink > 500) {
    heartVisible   = !heartVisible;
    lastHeartBlink = millis();
  }
  char secStr[6];
  itoa(secLeft, secStr, 10);
  const int BAR_X = 4, BAR_Y = 54, BAR_W = 120, BAR_H = 7;
  int filled = (int)((long)BAR_W * pct / 100);
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(22, 10, "Health Monitor");
    u8g2.drawHLine(0, 13, 128);
    if (heartVisible) {
      u8g2.drawCircle(3, 17, 2,
        U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
      u8g2.drawTriangle(1, 18, 5, 18, 3, 22);
    }
    u8g2.setFont(u8g2_font_logisoso24_tf);
    int numW = u8g2.getStrWidth(secStr);
    u8g2.drawStr((128 - numW) / 2, 48, secStr);
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr((128 + numW) / 2 + 3, 48, "sec");
    u8g2.drawStr(30, 26, "Measuring...");
    u8g2.drawFrame(BAR_X, BAR_Y, BAR_W, BAR_H);
    if (filled > 2)
      u8g2.drawBox(BAR_X + 1, BAR_Y + 1, filled - 2, BAR_H - 2);
    char pctStr[5];
    itoa(pct, pctStr, 10); strcat(pctStr, "%");
    int labelX = (pct > 85) ? BAR_X + 2 : BAR_X + filled + 2;
    if (labelX > 104) labelX = 104;
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(labelX, BAR_Y + 6, pctStr);
  } while (u8g2.nextPage());
}

void showReadings(int hr, float spo2) {
  char hrStr[12];
  char spo2Str[12];
  if (hr > 0)   { itoa(hr, hrStr, 10);          strcat(hrStr,   " BPM"); }
  else            strcpy(hrStr,   "---");
  if (spo2 > 0) { dtostrf(spo2, 4, 1, spo2Str); strcat(spo2Str, " %");  }
  else            strcpy(spo2Str, "---");
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(22, 10, "Health Monitor");
    u8g2.drawHLine(0, 13, 128);
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, 30, "HR  :");
    u8g2.setFont(u8g2_font_7x14B_tf);
    u8g2.drawStr(34, 28, hrStr);
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, 50, "SpO2:");
    u8g2.setFont(u8g2_font_7x14B_tf);
    u8g2.drawStr(34, 48, spo2Str);
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(100, 62, "DONE");
  } while (u8g2.nextPage());
}

// ─────────────────────────────────────────
//  Setup
// ─────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // ── DFPlayer boots FIRST — long delay ──
  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);
  delay(5000); // give DFPlayer full 5 seconds to boot and read SD card

  Wire.begin();
  u8g2.begin();

  // Welcome display BEFORE DFPlayer init
  showWelcome();

  // ── DFPlayer init with retry ──
  int retries = 0;
  while (!dfPlayer.begin(dfSerial, false)) {
    Serial.println("DFPlayer not found! Retrying...");
    retries++;
    delay(1000);
    if (retries > 5) {
      Serial.println("DFPlayer failed — continuing without voice");
      break;
    }
  }

  if (retries <= 5) {
    Serial.println("DFPlayer OK!");
    dfPlayer.volume(30);
    delay(1000);        // wait after volume — very important!
    dfPlayer.play(1);   // 0001.wav — Welcome
    delay(6000);        // wait full 6 seconds for welcome to finish
  }

  // MAX30102 (unchanged)
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST, 0x57)) {
    Serial.println("MAX30102 not found!");
    while (1);
  }
  particleSensor.setup(15, 4, 2, 400, 411, 16384);
  particleSensor.setPulseAmplitudeRed(0x0A);
  particleSensor.setPulseAmplitudeGreen(0);
  Serial.println("Ready!");

  // STEP 2: Place finger display + voice
  showPlaceFinger();
  dfPlayer.play(2);   // 0002.wav — Please place finger
  delay(5000);        // wait for audio to finish
}

// ─────────────────────────────────────────
//  Loop — sensor logic unchanged
//  Voice added only at state transitions
// ─────────────────────────────────────────
void loop() {
  particleSensor.check();
  if (!particleSensor.available()) return;

  uint32_t irValue  = particleSensor.getIR();
  uint32_t redValue = particleSensor.getRed();
  particleSensor.nextSample();

  if (millis() - lastHeartBlink > 600) {
    heartVisible   = !heartVisible;
    lastHeartBlink = millis();
  }

  // ══════════════════════════════════════
  //  STATE: WAIT_FINGER
  // ══════════════════════════════════════
  if (state == WAIT_FINGER) {
    if (irValue < 5000) {
      // No finger
      if (millis() - lastDisplayUpdate > 600) {
        lastDisplayUpdate = millis();
        showPlaceFinger();
      }
      resetSensor();
      voiceDetectedDone = false;
      voiceResultDone   = false;
      return;
    }

    // ── Finger just placed ──
    showFingerDetected();
    playWait(3, 3000); // 0003.wav — Finger detected
    voiceDetectedDone = true;

    countStart        = millis();
    lastDisplayUpdate = millis();
    lastState         = WAIT_FINGER;
    state             = COUNTING;
    return;
  }

  // ══════════════════════════════════════
  //  STATE: COUNTING (unchanged logic)
  // ══════════════════════════════════════
  if (state == COUNTING) {

    if (irValue < 5000) {
      // Finger removed during counting
      showFingerNotDetected();
      playWait(4, 3000); // 0004.wav — Finger not detected
      showPlaceFinger();
      playWait(2, 4000); // 0002.wav — Please place finger again
      resetSensor();
      lastDisplayUpdate = 0;
      state = WAIT_FINGER;
      return;
    }

    // HR beat detection (unchanged)
    if (checkForBeat(irValue)) {
      long delta = millis() - lastBeat;
      lastBeat   = millis();
      float bpm  = 60.0f / (delta / 1000.0f);
      if (bpm > 40 && bpm < 200) {
        rates[rateSpot++] = (byte)bpm;
        rateSpot %= RATE_SIZE;
        beatAvg = 0;
        for (byte x = 0; x < RATE_SIZE; x++) beatAvg += rates[x];
        beatAvg /= RATE_SIZE;
      }
    }

    // SpO2 (unchanged)
    if (irValue > 0 && redValue > 0) {
      float ratio = (float)redValue / (float)irValue;
      n_spo2 = constrain(110.0f - 25.0f * ratio, 85.0f, 100.0f);
    }

    // Countdown display (unchanged)
    if (millis() - lastDisplayUpdate > 250) {
      lastDisplayUpdate = millis();
      showCountdown(secondsLeft(), progressPercent());
      Serial.print("Countdown: "); Serial.print(secondsLeft());
      Serial.print("s | HR: ");    Serial.print(beatAvg);
      Serial.print(" | SpO2: ");   Serial.println(n_spo2, 1);
    }

    // 30 seconds done
    if (millis() - countStart >= MEASURE_DURATION) {
      Serial.println("Done!");
      Serial.print("HR: ");   Serial.println(beatAvg);
      Serial.print("SpO2: "); Serial.println(n_spo2, 1);

      // Show results
      showReadings(beatAvg, n_spo2);
      delay(1000);

      // STEP 5: Speak HR
      playWait(5, 3000);        // 0005.wav — Your heart rate is
      speakNumber(beatAvg);
      delay(300);
      playWait(6, 2500);        // 0006.wav — beats per minute
      delay(800);

      // STEP 6: Speak SpO2
      playWait(7, 3000);        // 0007.wav — Your oxygen level is
      speakNumber((int)n_spo2);
      delay(300);
      playWait(36, 2000);       // 0036.wav — percent

      // Show results again
      showReadings(beatAvg, n_spo2);
      lastDisplayUpdate = millis();
      voiceResultDone   = true;
      state = SHOWING;
    }
    return;
  }

  // ══════════════════════════════════════
  //  STATE: SHOWING (unchanged logic)
  // ══════════════════════════════════════
  if (state == SHOWING) {
    if (irValue < 5000) {
      // Finger removed → restart
      showFingerNotDetected();
      playWait(4, 3000); // 0004.wav
      showPlaceFinger();
      playWait(2, 4000); // 0002.wav
      resetSensor();
      lastDisplayUpdate = 0;
      voiceResultDone   = false;
      state = WAIT_FINGER;
      return;
    }
    if (millis() - lastDisplayUpdate > 2000) {
      lastDisplayUpdate = millis();
      showReadings(beatAvg, n_spo2);
    }
  }
}