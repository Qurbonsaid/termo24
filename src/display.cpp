#include "display.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

static LiquidCrystal_I2C lcd(LCD_I2C_ADDR, 16, 2);

static unsigned long blinkToggledAt = 0;
static bool blinkShowingWarning = true;
static const unsigned long BLINK_INTERVAL_MS = 1000;

static unsigned long splashStartedAt = 0;
static const unsigned long MIN_SPLASH_MS = 400; // below this, skip the splash

void initDisplay()
{
  lcd.init();
  lcd.backlight();
  lcd.clear();
}

static String padTo16(const String &s)
{
  String out = s;
  if (out.length() > 16)
  {
    out = out.substring(0, 16);
  }
  else
  {
    while (out.length() < 16)
      out += ' ';
  }
  return out;
}

void lcdShowLine(uint8_t row, const String &text)
{
  if (row > 1)
    return;
  lcd.setCursor(0, row);
  lcd.print(padTo16(text));
}

static String formatTempLine(const char *label, float tempC)
{
  char buf[17];
  if (tempC <= -100.0f)
  { // DEVICE_DISCONNECTED_C is -127.0
    snprintf(buf, sizeof(buf), "%-8s XATOLIK", label);
  }
  else
  {
    // "KIRISH:  XX.XX C " / "CHIQISH: XX.XX C " — label padded, 2 decimals
    snprintf(buf, sizeof(buf), "%-8s %5.2f C", label, tempC);
  }
  return padTo16(String(buf));
}

static String formatHottestLine(float hottestC, uint8_t hottestChannel)
{
  char buf[17];
  if (hottestC <= -100.0f)
  {
    snprintf(buf, sizeof(buf), "MAX CH%02u XATOLIK", hottestChannel);
  }
  else
  {
    snprintf(buf, sizeof(buf), "MAX CH%02u %5.2fC", hottestChannel, hottestC);
  }
  return padTo16(String(buf));
}

void lcdShowHottest(float hottestC, uint8_t hottestChannel)
{
  lcdShowLine(0, formatHottestLine(hottestC, hottestChannel));
  lcdShowLine(1, "MAX6675 12 kanal");
}

void lcdBlinkNoInternet(float hottestC, uint8_t hottestChannel)
{
  unsigned long now = millis();
  if (now - blinkToggledAt >= BLINK_INTERVAL_MS)
  {
    blinkToggledAt = now;
    blinkShowingWarning = !blinkShowingWarning;

    if (blinkShowingWarning)
    {
      lcdShowLine(0, "internetga");
      lcdShowLine(1, "ulanmagan!");
    }
    else
    {
      lcdShowHottest(hottestC, hottestChannel);
    }
  }
}

void splashStart()
{
  splashStartedAt = millis();
  lcd.clear();
  lcdShowLine(0, "Sensorlar ulash");
}

void splashShowIfSlow()
{
  // If the OneWire scan that follows splashStart() takes at least
  // MIN_SPLASH_MS, the message set in splashStart() will already have been
  // visible long enough. If it finished faster than that, clear immediately
  // so there's no imperceptible flash — nothing else to do here since
  // splashStart() already wrote the line; callers just skip calling this
  // when elapsed < MIN_SPLASH_MS is not the case. See main.cpp usage.
  unsigned long elapsed = millis() - splashStartedAt;
  if (elapsed < MIN_SPLASH_MS)
  {
    lcd.clear(); // scan was fast — wipe the splash before it's perceptible
  }
}
