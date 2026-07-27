#include "config.h"
#include <Preferences.h>

static const char *NVS_NAMESPACE = "telemetry";

String romToString(const uint8_t rom[8])
{
  char buf[17];
  for (int i = 0; i < 8; i++)
  {
    sprintf(buf + i * 2, "%02X", rom[i]);
  }
  buf[16] = '\0';
  return String(buf);
}

bool stringToRom(const String &hex, uint8_t out[8])
{
  if (hex.length() != 16)
    return false;
  for (int i = 0; i < 8; i++)
  {
    char byteStr[3] = {hex[i * 2], hex[i * 2 + 1], '\0'};
    char *endPtr;
    long val = strtol(byteStr, &endPtr, 16);
    if (*endPtr != '\0')
      return false;
    out[i] = (uint8_t)val;
  }
  return true;
}

bool loadConfig(DeviceConfig &out)
{
  memset(&out, 0, sizeof(out)); // guarantee safe, empty defaults even if the
                                // "telemetry" namespace doesn't exist yet
                                // (first boot) or prefs.begin() fails below —
                                // callers must never see uninitialized stack
                                // memory in ssid/device_uuid/etc.

  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, true /* read-only */))
  {
    out.tz_offset_sec = 5 * 3600; // sensible default even on a cold NVS
    strncpy(out.tz_name, "Toshkent / Termiz (UTC+5)", sizeof(out.tz_name) - 1);
    return false;
  }

  out.configured = prefs.getBool("configured", false);

  String ssid = prefs.getString("wifi_ssid", "");
  String pass = prefs.getString("wifi_pass", "");
  String api = prefs.getString("api_url", "");
  String uuid = prefs.getString("device_uuid", "");
  String tzn = prefs.getString("tz_name", "Asia/Tashkent");
  out.tz_offset_sec = prefs.getInt("tz_offset", 5 * 3600); // default UTC+5

  ssid.toCharArray(out.ssid, sizeof(out.ssid));
  pass.toCharArray(out.pass, sizeof(out.pass));
  api.toCharArray(out.api_url, sizeof(out.api_url));
  uuid.toCharArray(out.device_uuid, sizeof(out.device_uuid));
  tzn.toCharArray(out.tz_name, sizeof(out.tz_name));

  String kirishHex = prefs.getString("rom_kirish", "");
  String chiqishHex = prefs.getString("rom_chiqish", "");
  bool haveRoms = stringToRom(kirishHex, out.kirish_rom) &&
                  stringToRom(chiqishHex, out.chiqish_rom);

  prefs.end();

  bool complete = out.configured && ssid.length() > 0 && api.length() > 0 &&
                  uuid.length() > 0 && haveRoms;
  out.configured = complete;
  return complete;
}

bool saveConfig(const DeviceConfig &cfg)
{
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, false /* read-write */))
  {
    return false;
  }

  prefs.putString("wifi_ssid", cfg.ssid);
  prefs.putString("wifi_pass", cfg.pass);
  prefs.putString("api_url", cfg.api_url);
  prefs.putString("device_uuid", cfg.device_uuid);
  prefs.putString("tz_name", cfg.tz_name);
  prefs.putInt("tz_offset", cfg.tz_offset_sec);
  prefs.putString("rom_kirish", romToString(cfg.kirish_rom));
  prefs.putString("rom_chiqish", romToString(cfg.chiqish_rom));
  prefs.putBool("configured", true);

  prefs.end();
  return true;
}

void clearConfig()
{
  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false))
  {
    prefs.clear();
    prefs.end();
  }
}