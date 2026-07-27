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

static DetectedSensor detected[MAX_SENSORS];
static int detectedCount = 0;
static unsigned long lastConversionKick = 0;
static const unsigned long POLL_CONVERSION_MS = 900; // > 750ms 12-bit conv time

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

static String romOrPlaceholder(int idx)
{
  if (idx < detectedCount && detected[idx].valid)
    return romToString(detected[idx].rom);
  return String("kutilmoqda...");
}

static String tempOrPlaceholder(int idx)
{
  if (idx < detectedCount && detected[idx].valid)
  {
    char buf[8];
    snprintf(buf, sizeof(buf), "%.2f", detected[idx].tempC);
    return String(buf);
  }
  return String("--.--");
}

static void handleRoot()
{
  DeviceConfig cfg;
  loadConfig(cfg); // best-effort — fields stay blank/defaults if not yet configured

  String page = FPSTR(CONFIG_PAGE_HTML);
  page.replace("%SSID%", cfg.ssid);
  page.replace("%PASS%", ""); // never re-populate the saved password into the form
  page.replace("%API_URL%", cfg.api_url);
  page.replace("%DEVICE_UUID%", cfg.device_uuid);
  page.replace("%TZ_OPTIONS%", buildTzOptions(cfg.tz_offset_sec ? cfg.tz_offset_sec : 5 * 3600));
  page.replace("%ROM0%", romOrPlaceholder(0));
  page.replace("%ROM1%", romOrPlaceholder(1));
  page.replace("%TEMP0%", tempOrPlaceholder(0));
  page.replace("%TEMP1%", tempOrPlaceholder(1));

  server.send(200, "text/html", page);
}

// Compact plain-text live readout: "<rom0>,<temp0>;<rom1>,<temp1>"
// Deliberately not JSON — see the design note at the top of portal.h.
static void handleTemps()
{
  String out;
  out += romOrPlaceholder(0);
  out += ",";
  out += tempOrPlaceholder(0);
  out += ";";
  out += romOrPlaceholder(1);
  out += ",";
  out += tempOrPlaceholder(1);
  server.send(200, "text/plain", out);
}

static void handleSave()
{
  if (!server.hasArg("ssid") || !server.hasArg("api_url") ||
      !server.hasArg("device_uuid") || !server.hasArg("rom_kirish") ||
      !server.hasArg("rom_chiqish"))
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

  bool romsOk = stringToRom(server.arg("rom_kirish"), cfg.kirish_rom) &&
                stringToRom(server.arg("rom_chiqish"), cfg.chiqish_rom);

  if (!romsOk)
  {
    server.send(400, "text/plain", "Sensor tanlash noto'g'ri, qaytadan urinib ko'ring.");
    return;
  }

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

  detectedCount = scanSensors(detected);
  requestConversionAsync();
  lastConversionKick = millis();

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

    unsigned long now = millis();
    if (now - lastConversionKick >= POLL_CONVERSION_MS)
    {
      lastConversionKick = now;
      for (int i = 0; i < detectedCount; i++)
      {
        if (detected[i].valid)
        {
          detected[i].tempC = readByRom(detected[i].rom);
        }
      }
      requestConversionAsync();
    }
  }
}