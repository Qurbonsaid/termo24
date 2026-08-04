#include "webportal.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include "portal.h"
#include "config.h"
#include "sensors.h"
#include "display.h"

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_SUBNET(255, 255, 255, 0);
static const byte DNS_PORT = 53;

static DNSServer dnsServer;
static WebServer server(80);

static SensorReading detected[NTC_SENSOR_COUNT];

struct TzOption
{
  const char *label;
  int32_t offsetSec;
};
static const TzOption TZ_OPTIONS[] = {
    {"Toshkent / Termiz (UTC+5)", 5 * 3600},
    {"Yekaterinburg (UTC+5)", 5 * 3600},
    {"Olma-Ota / Bishkek (UTC+6)", 6 * 3600},
    {"Dushanbe (UTC+5)", 5 * 3600},
    {"Moskva (UTC+3)", 3 * 3600},
    {"UTC+0", 0},
};
static const int TZ_OPTION_COUNT = sizeof(TZ_OPTIONS) / sizeof(TZ_OPTIONS[0]);

static String buildTzOptions(int32_t currentOffsetSec)
{
  String out;
  for (int i = 0; i < TZ_OPTION_COUNT; i++)
  {
    out += "<option value=\"";
    out += String(TZ_OPTIONS[i].offsetSec);
    out += "\"";
    if (TZ_OPTIONS[i].offsetSec == currentOffsetSec)
      out += " selected";
    out += ">";
    out += TZ_OPTIONS[i].label;
    out += "</option>";
  }
  return out;
}

static String tempOrPlaceholder(float tempC)
{
  if (tempC <= -100.0f)
    return String("--.--");

  char buf[8];
  snprintf(buf, sizeof(buf), "%.2f", tempC);
  return String(buf);
}

static String buildSensorRows(const SensorReading sensorReadings[NTC_SENSOR_COUNT])
{
  String out;
  for (uint8_t i = 0; i < NTC_SENSOR_COUNT; ++i)
  {
    out += "<div class=\"sensor-row\">";
    out += "<span class=\"role-label\">CH";
    if (sensorReadings[i].channel < 10)
      out += '0';
    out += String(sensorReadings[i].channel);
    out += "</span><span class=\"sensor-pin\">ADC GPIO ";
    out += String(sensorReadings[i].pin);
    out += "</span><span class=\"sensor-temp\" id=\"temp-";
    out += String(sensorReadings[i].channel);
    out += "\">";
    out += tempOrPlaceholder(sensorReadings[i].tempC);
    out += "&deg;C</span></div>";
  }
  return out;
}

static void handleRoot()
{
  DeviceConfig cfg;
  loadConfig(cfg); // best-effort — fields stay blank/defaults if not yet configured

  readSensors(detected);

  String page = FPSTR(CONFIG_PAGE_HTML);
  page.replace("%SSID%", cfg.ssid);
  page.replace("%PASS%", ""); // never re-populate the saved password into the form
  page.replace("%API_URL%", cfg.api_url);
  page.replace("%DEVICE_UUID%", cfg.device_uuid);
  page.replace("%TZ_OPTIONS%", buildTzOptions(cfg.tz_offset_sec ? cfg.tz_offset_sec : 5 * 3600));
  page.replace("%SENSOR_ROWS%", buildSensorRows(detected));

  server.send(200, "text/html", page);
}

// Compact plain-text live readout: "<channel>,<temp>;<channel>,<temp>;..."
// Deliberately not JSON — see the design note at the top of portal.h.
static void handleTemps()
{
  readSensors(detected);

  String out;
  for (uint8_t i = 0; i < NTC_SENSOR_COUNT; ++i)
  {
    if (i > 0)
      out += ";";
    out += String(detected[i].channel);
    out += ",";
    out += tempOrPlaceholder(detected[i].tempC);
  }
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
  server.send(200, "text/plain", out);
}

static void handleSave()
{
  if (!server.hasArg("ssid") || !server.hasArg("api_url") ||
      !server.hasArg("device_uuid"))
  {
    server.send(400, "text/plain", "Majburiy maydonlar to'ldirilmagan.");
    return;
  }

  DeviceConfig cfg;
  memset(&cfg, 0, sizeof(cfg));

  server.arg("ssid").toCharArray(cfg.ssid, sizeof(cfg.ssid));
  server.arg("pass").toCharArray(cfg.pass, sizeof(cfg.pass));
  server.arg("api_url").toCharArray(cfg.api_url, sizeof(cfg.api_url));
  server.arg("device_uuid").toCharArray(cfg.device_uuid, sizeof(cfg.device_uuid));
  cfg.tz_offset_sec = server.arg("tz").toInt();
  const char *tzLabel = "custom";
  for (int i = 0; i < TZ_OPTION_COUNT; i++)
  {
    if (TZ_OPTIONS[i].offsetSec == cfg.tz_offset_sec)
    {
      tzLabel = TZ_OPTIONS[i].label;
      break;
    }
  }
  strncpy(cfg.tz_name, tzLabel, sizeof(cfg.tz_name) - 1);

  if (!saveConfig(cfg))
  {
    server.send(500, "text/plain", "NVS yozishda xatolik.");
    return;
  }

  server.send(200, "text/html", FPSTR(SAVE_OK_HTML));
  lcdShowLine(0, "Saqlandi.");
  lcdShowLine(1, "Qayta yuklanmoqda");
  delay(2000); // let the flash write settle and the response actually flush
  ESP.restart();
}

// Any URL the server doesn't recognize is treated as an OS captive-portal
// probe (e.g. /generate_204, /hotspot-detect.html, /connecttest.txt) and
// redirected to the root config page, which is what makes the phone/laptop
// pop its native "sign in to network" prompt.
static void handleNotFound()
{
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

void runConfigPortal()
{
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_SUBNET);
  WiFi.softAP("Termo-24-Config"); // open network, no password, per spec

  dnsServer.start(DNS_PORT, "*", AP_IP);

  lcdShowLine(0, "AP REJIM FAOL");
  lcdShowLine(1, "IP: 192.168.4.1");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/temps", HTTP_GET, handleTemps);
  server.onNotFound(handleNotFound);
  server.begin();

  // This loop only exits via ESP.restart() inside handleSave().
  for (;;)
  {
    dnsServer.processNextRequest();
    server.handleClient();
  }
}