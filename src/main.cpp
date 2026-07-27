#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include "config.h"
#include "sensors.h"
#include "display.h"
#include "webportal.h"
#include "telemetry.h"

static const unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RECONNECT_INTERVAL_MS = 30000;
static const unsigned long TELEMETRY_INTERVAL_MS = 10UL * 1000UL; // 10 sec, 5UL * 60UL * 1000UL; // 5 min
static const unsigned long CONVERSION_KICK_INTERVAL_MS = 1000;    // LCD refresh cadence

DeviceConfig cfg;

// Non-blocking DS18B20 conversion state machine
enum ConvState
{
  CONV_IDLE,
  CONV_WAITING
};
static ConvState convState = CONV_IDLE;
static unsigned long convKickedAt = 0;

static float lastKirishC = -127.0f;
static float lastChiqishC = -127.0f;

static unsigned long lastReconnectAttempt = 0;
static unsigned long lastTelemetryAt = 0;

static void attemptWifiConnect()
{
  lcdShowLine(0, "WiFi ulanmoqda.");
  lcdShowLine(1, "");
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.ssid, cfg.pass);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS)
  {
    delay(250); // short bounded wait only during the initial boot handshake —
                // acceptable here per spec section 5.1; the main loop itself
                // never blocks like this once operation starts.
  }
}

void setup()
{
  Serial.begin(115200);

  // Remap I2C to GPIO 8/9 *before* touching the LCD. LiquidCrystal_I2C's
  // init() calls Wire.begin() internally with no arguments — on the
  // espressif32 Arduino core (>=2.x) a second begin() with sda/scl left at
  // their -1 defaults is a no-op that keeps whatever bus config is already
  // active, so our 8/9 mapping here is preserved rather than overwritten
  // with the chip's default SDA/SCL pins.
  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN);
  initDisplay();
  splashStart(); // "Sensorlar ulash" — only actually seen if the next step is slow

  initSensors();
  splashShowIfSlow(); // wipes the splash immediately if init was fast

  bool haveConfig = loadConfig(cfg);
  if (!haveConfig)
  {
    // No valid saved config (first boot, or a previous save was incomplete)
    runConfigPortal(); // never returns
  }

  attemptWifiConnect();
  if (WiFi.status() != WL_CONNECTED)
  {
    // Couldn't join the saved network within the timeout — drop into the
    // same config portal so a technician can fix credentials on site.
    runConfigPortal(); // never returns
  }

  lcdShowLine(0, "");
  lcdShowLine(1, "");

  syncTimeIfNeeded(cfg.tz_offset_sec);

  convState = CONV_IDLE;
  lastReconnectAttempt = millis();
  lastTelemetryAt = millis() - TELEMETRY_INTERVAL_MS; // send once shortly after boot
}

static void serviceSensorConversion()
{
  unsigned long now = millis();

  if (convState == CONV_IDLE)
  {
    if (now - convKickedAt >= CONVERSION_KICK_INTERVAL_MS)
    {
      requestConversionAsync();
      convKickedAt = now;
      convState = CONV_WAITING;
    }
  }
  else
  { // CONV_WAITING
    if (isConversionReady())
    {
      lastKirishC = readByRom(cfg.kirish_rom);
      lastChiqishC = readByRom(cfg.chiqish_rom);
      convState = CONV_IDLE;
    }
  }
}

static void serviceWifi()
{
  unsigned long now = millis();
  if (WiFi.status() != WL_CONNECTED)
  {
    if (now - lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS)
    {
      lastReconnectAttempt = now;
      WiFi.disconnect();
      WiFi.begin(cfg.ssid, cfg.pass); // non-blocking kick; status checked next tick
    }
  }
}

static void serviceDisplay()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    lcdBlinkNoInternet(lastKirishC, lastChiqishC);
  }
  else
  {
    lcdShowTemps(lastKirishC, lastChiqishC);
  }
}

static void serviceTelemetry()
{
  unsigned long now = millis();
  if (now - lastTelemetryAt < TELEMETRY_INTERVAL_MS)
    return;
  lastTelemetryAt = now;

  if (WiFi.status() != WL_CONNECTED)
    return; // skip this cycle per fail-safe spec

  syncTimeIfNeeded(cfg.tz_offset_sec); // no-op if already synced; retries if not
  int httpCode = sendTelemetry(cfg, lastKirishC, lastChiqishC);
  if (httpCode > 0)
  {
    Serial.printf("[telemetry] POST ok, HTTP %d\n", httpCode);
  }
  else
  {
    // -1 wifi down, -2 http.begin() failed (bad host/port), -3 api_url
    // missing/unrecognized scheme, other negatives are HTTPClient's own
    // transport error codes (timeout, connection refused, etc.)
    Serial.printf("[telemetry] POST failed, code %d\n", httpCode);
  }
}

void loop()
{
  serviceSensorConversion();
  serviceWifi();
  serviceDisplay();
  serviceTelemetry();
}