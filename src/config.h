#pragma once
#include <Arduino.h>

// A OneWire ROM address is 8 bytes (family code + 6-byte serial + CRC).
typedef uint8_t RomAddr[8];

struct DeviceConfig {
  char ssid[33];
  char pass[65];
  char api_url[160];
  char device_uuid[40];
  char tz_name[40];     // human label, e.g. "Asia/Tashkent"
  int32_t tz_offset_sec; // fixed UTC offset in seconds, e.g. 18000 for UTC+5
  RomAddr kirish_rom;    // ROM address chosen as INPUT sensor during setup
  RomAddr chiqish_rom;   // ROM address chosen as OUTPUT sensor during setup
  bool configured;       // true once wifi+sensors have been set at least once
};

// Loads config from NVS ("telemetry" namespace) into `out`.
// Returns true if a previously-saved, fully configured device was found.
bool loadConfig(DeviceConfig &out);

// Persists `cfg` to NVS. Returns true on success.
bool saveConfig(const DeviceConfig &cfg);

// Wipes the "telemetry" namespace (used for factory reset / recovery).
void clearConfig();

// Helpers
String romToString(const uint8_t rom[8]);      // "28FFD2AABBCCDDEE"
bool stringToRom(const String &hex, uint8_t out[8]); // inverse of the above
