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
static const unsigned long SENSOR_REFRESH_INTERVAL_MS = 1000;     // LCD refresh cadence

DeviceConfig cfg;

static float lastHottestC = -127.0f;
static uint8_t lastHottestChannel = 0;
static unsigned long lastSensorReadAt = 0;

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

  lastReconnectAttempt = millis();
  lastTelemetryAt = millis() - TELEMETRY_INTERVAL_MS; // send once shortly after boot
  lastSensorReadAt = millis() - SENSOR_REFRESH_INTERVAL_MS;
}

static void serviceSensors()
{
  unsigned long now = millis();

  if (now - lastSensorReadAt < SENSOR_REFRESH_INTERVAL_MS)
    return;

  lastSensorReadAt = now;

  float hottestC;
  uint8_t hottestChannel;
  if (readHottestSensor(hottestC, hottestChannel))
  {
    lastHottestC = hottestC;
    lastHottestChannel = hottestChannel;
  }
  else
  {
    lastHottestC = -127.0f;
    lastHottestChannel = 0;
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
    lcdBlinkNoInternet(lastHottestC, lastHottestChannel);
  }
  else
  {
    lcdShowHottest(lastHottestC, lastHottestChannel);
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
  int httpCode = sendTelemetry(cfg, lastHottestC, lastHottestChannel);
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
  serviceSensors();
  serviceWifi();
  serviceDisplay();
  serviceTelemetry();
}