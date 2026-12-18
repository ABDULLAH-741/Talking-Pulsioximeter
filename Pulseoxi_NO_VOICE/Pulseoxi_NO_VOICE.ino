#include <Wire.h>
#include <U8g2lib.h>
#include "MAX30105.h"
#include "heartRate.h"

U8G2_SH1106_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
MAX30105 particleSensor;

// ── HR beat detection ──
const byte RATE_SIZE = 6;
byte  rates[RATE_SIZE];
byte  rateSpot = 0;
long  lastBeat = 0;
int   beatAvg  = 0;

// ── SpO2 ──
float n_spo2 = 0;

// ── Countdown / state machine ──
#define MEASURE_DURATION 30000UL   // 30 seconds in ms

enum State { WAIT_FINGER, COUNTING, SHOWING };
State state = WAIT_FINGER;

unsigned long countStart      = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastHeartBlink  = 0;
bool          heartVisible    = true;

// ─────────────────────────────────────────
//  Helpers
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
//  Display functions
// ─────────────────────────────────────────
void showSplash() {
  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_7x14B_tf);
    u8g2.drawStr(14, 14, "Health Monitor");
    u8g2.drawHLine(0, 18, 128);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(30, 32, "For Friend");
    u8g2.drawStr(40, 44, "(^_^)");
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(15, 60, "Initializing...");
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
    // Blinking arrow hint
    if (heartVisible) {
      u8g2.drawStr(54, 60, "v v v");
    }
  } while (u8g2.nextPage());
}

// ── Progress bar + countdown screen ──
void showCountdown(int secLeft, int pct) {
  // Blink the tiny heart icon
  if (millis() - lastHeartBlink > 500) {
    heartVisible = !heartVisible;
    lastHeartBlink = millis();
  }

  char secStr[6];
  itoa(secLeft, secStr, 10);

  // Progress bar geometry
  const int BAR_X = 4;
  const int BAR_Y = 54;
  const int BAR_W = 120;
  const int BAR_H = 7;
  int filled = (int)((long)BAR_W * pct / 100);

  u8g2.firstPage();
  do {
    // ── Header ──
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(22, 10, "Health Monitor");
    u8g2.drawHLine(0, 13, 128);

    // ── Blinking heart icon (top-left, 9x8 px) ──
    if (heartVisible) {
      // Two small circles + triangle = pixel heart
      u8g2.drawCircle(3, 17, 2, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
      u8g2.drawTriangle(1, 18, 5, 18, 3, 22);
    }

    // ── Big countdown number ──
    u8g2.setFont(u8g2_font_logisoso24_tf);      // 24-px tall digits
    int numW = u8g2.getStrWidth(secStr);
    u8g2.drawStr((128 - numW) / 2, 48, secStr); // centred

    // ── "sec" unit, small, right of number ──
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr((128 + numW) / 2 + 3, 48, "sec");

    // ── "Measuring..." label ──
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(30, 26, "Measuring...");

    // ── Progress bar outline ──
    u8g2.drawFrame(BAR_X, BAR_Y, BAR_W, BAR_H);

    // ── Progress bar fill (solid) ──
    if (filled > 2)
      u8g2.drawBox(BAR_X + 1, BAR_Y + 1, filled - 2, BAR_H - 2);

    // ── Percentage label inside / right of bar ──
    char pctStr[5];
    itoa(pct, pctStr, 10);
    strcat(pctStr, "%");
    // Place to the right of bar if near end, else inside
    int labelX = (pct > 85) ? BAR_X + 2 : BAR_X + filled + 2;
    // Keep label inside display
    if (labelX > 104) labelX = 104;
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(labelX, BAR_Y + 6, pctStr);

  } while (u8g2.nextPage());
}

// ── Final readings screen ──
void showReadings(int hr, float spo2) {
  char hrStr[12];
  char spo2Str[12];

  if (hr > 0)   { itoa(hr, hrStr, 10);           strcat(hrStr,   " BPM"); }
  else            strcpy(hrStr,   "---");

  if (spo2 > 0) { dtostrf(spo2, 4, 1, spo2Str);  strcat(spo2Str, " %");  }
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

    // Small "DONE" badge bottom-right
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(100, 62, "DONE");

  } while (u8g2.nextPage());
}

// ─────────────────────────────────────────
//  Setup
// ─────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(3000);
  Wire.begin();

  u8g2.begin();
  showSplash();
  delay(2000);

  if (!particleSensor.begin(Wire, I2C_SPEED_FAST, 0x57)) {
    Serial.println("MAX30102 not found!");
    while (1);
  }

  particleSensor.setup(15, 4, 2, 400, 411, 16384);
  particleSensor.setPulseAmplitudeRed(0x0A);
  particleSensor.setPulseAmplitudeGreen(0);

  Serial.println("Ready! Place finger...");
  showPlaceFinger();
}

// ─────────────────────────────────────────
//  Loop
// ─────────────────────────────────────────
void loop() {
  particleSensor.check();
  if (!particleSensor.available()) return;

  uint32_t irValue  = particleSensor.getIR();
  uint32_t redValue = particleSensor.getRed();
  particleSensor.nextSample();

  // ── Blink timer (shared by WAIT_FINGER screen) ──
  if (millis() - lastHeartBlink > 600) {
    heartVisible = !heartVisible;
    lastHeartBlink = millis();
  }

  // ══════════════════════════════════════
  //  STATE: WAIT_FINGER
  // ══════════════════════════════════════
  if (state == WAIT_FINGER) {
    if (irValue < 5000) {
      // No finger — keep showing prompt
      if (millis() - lastDisplayUpdate > 600) {
        lastDisplayUpdate = millis();
        showPlaceFinger();
      }
      // Reset accumulators so we start fresh
      beatAvg  = 0;
      n_spo2   = 0;
      rateSpot = 0;
      for (byte x = 0; x < RATE_SIZE; x++) rates[x] = 0;
      return;
    }
    // Finger detected → start 30-second countdown
    countStart = millis();
    state      = COUNTING;
    Serial.println("Finger detected! Starting 30-second measurement...");
    return;
  }

  // ══════════════════════════════════════
  //  STATE: COUNTING  (30 s measurement)
  // ══════════════════════════════════════
  if (state == COUNTING) {
    // If finger removed, reset
    if (irValue < 5000) {
      Serial.println("Finger removed! Restarting.");
      state    = WAIT_FINGER;
      beatAvg  = 0;
      n_spo2   = 0;
      rateSpot = 0;
      for (byte x = 0; x < RATE_SIZE; x++) rates[x] = 0;
      lastDisplayUpdate = 0;
      return;
    }

    // ── HR: beat detection ──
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

    // ── SpO2: simple ratio formula ──
    if (irValue > 0 && redValue > 0) {
      float ratio = (float)redValue / (float)irValue;
      n_spo2 = constrain(110.0f - 25.0f * ratio, 85.0f, 100.0f);
    }

    // ── Update countdown display (~4 fps is enough) ──
    if (millis() - lastDisplayUpdate > 250) {
      lastDisplayUpdate = millis();
      int sl  = secondsLeft();
      int pct = progressPercent();
      showCountdown(sl, pct);

      Serial.print("Countdown: ");
      Serial.print(sl);
      Serial.print("s | HR: ");
      Serial.print(beatAvg);
      Serial.print(" BPM | SpO2: ");
      Serial.print(n_spo2, 1);
      Serial.println(" %");
    }

    // ── 30 seconds done → move to SHOWING ──
    if (millis() - countStart >= MEASURE_DURATION) {
      state = SHOWING;
      Serial.println("Measurement complete!");
      Serial.print("Final HR: ");
      Serial.print(beatAvg);
      Serial.print(" BPM  |  Final SpO2: ");
      Serial.print(n_spo2, 1);
      Serial.println(" %");
      showReadings(beatAvg, n_spo2);
      lastDisplayUpdate = millis();
    }
    return;
  }

  // ══════════════════════════════════════
  //  STATE: SHOWING  (results screen)
  // ══════════════════════════════════════
  if (state == SHOWING) {
    // If finger is removed, go back to waiting
    if (irValue < 5000) {
      state = WAIT_FINGER;
      beatAvg  = 0;
      n_spo2   = 0;
      rateSpot = 0;
      for (byte x = 0; x < RATE_SIZE; x++) rates[x] = 0;
      lastDisplayUpdate = 0;
      showPlaceFinger();
      return;
    }

    // Refresh display every 2 seconds (values are frozen)
    if (millis() - lastDisplayUpdate > 2000) {
      lastDisplayUpdate = millis();
      showReadings(beatAvg, n_spo2);
    }
  }
}