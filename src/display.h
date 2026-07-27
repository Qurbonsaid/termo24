#pragma once
#include <Arduino.h>

#define LCD_SDA_PIN 8
#define LCD_SCL_PIN 9
#define LCD_I2C_ADDR 0x27

// Call once from setup(), after Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN).
void initDisplay();

// Writes `text` to the given row (0 or 1), space-padded/truncated to 16 chars.
void lcdShowLine(uint8_t row, const String &text);

// Renders both sensor readings in the standard two-line format:
//   "KIRISH:  XX.XX C "
//   "CHIQISH: XX.XX C "
// Pass DEVICE_DISCONNECTED_C-range values (<= -100) to render "XATOLIK"
// instead of a numeric reading for that line.
void lcdShowTemps(float kirishC, float chiqishC);

// Call every loop iteration when Wi-Fi is down. Every ~1s it toggles between
// "internetga ulanmagan!" (both lines) and the last known sensor readings.
// Non-blocking — uses millis() internally, safe to call every loop().
void lcdBlinkNoInternet(float kirishC, float chiqishC);

// Shows the boot splash ("Sensorlar ulash...") only if at least
// MIN_SPLASH_MS has elapsed since splashStart() was called — otherwise it's
// skipped so a fast OneWire scan doesn't produce an imperceptible flash.
void splashStart();
void splashShowIfSlow();
