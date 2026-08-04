# Termo 24 Module Firmware

ESP32-S3-DevKitC-1 firmware for smart boiler-room ("katyolniy") monitoring
across Termez City. Reads 12 MAX6675 thermocouple channels, shows the hottest
reading on a 16x2 I2C LCD, and POSTs telemetry over HTTPS every 5 minutes.

## Build

```
pio run                 # compile
pio run -t upload       # flash
pio device monitor      # serial log at 115200 baud
```

## First boot / on-site setup

1. Power on. If no valid config is saved, or if the saved Wi-Fi credentials
   fail to connect within 15s, the device opens an **open AP** called
   `Termo-24-Config` and the LCD shows `AP REJIM FAOL` / `IP: 192.168.4.1`.
2. Connect a phone/laptop to that AP — the OS should pop its native
   "sign in to network" prompt automatically (DNS catch-all redirects every
   probe domain to the config page). If it doesn't, browse to
   `http://192.168.4.1/` manually.
3. Fill in Wi-Fi SSID/password, the HTTPS API endpoint, device UUID, and pick
   a timezone.
4. Under "MAX6675 sensorlar", the 12 fixed channels are listed with their
   live temperatures (updates ~1x/second). The wiring is fixed in firmware:
   SO on GPIO18, SCK on GPIO17, and the 12 CS lines on GPIO1, 2, 3, 4, 5,
   6, 7, 15, 16, 10, 11, and 14.
5. Save. The device writes everything to NVS and reboots into normal
   operation.

## File layout

| File | Responsibility |
|---|---|
| `src/main.cpp` | setup()/loop() state machine — boot sequence, fixed-pin MAX6675 polling, Wi-Fi watchdog, telemetry timer |
| `src/config.h/.cpp` | `DeviceConfig` struct + NVS (`Preferences`) load/save, ROM hex helpers kept for portal compatibility |
| `src/sensors.h/.cpp` | MAX6675 reader — fixed GPIO map, all-channel snapshot, hottest-channel selection |
| `src/display.h/.cpp` | 16x2 LCD wrapper, hottest-temp formatting, non-blocking "internetga ulanmagan!" blink, splash-skip-if-fast logic |
| `src/webportal.h/.cpp` | AP + DNSServer captive portal + WebServer routes (`/`, `/save`, `/temps`) |
| `src/portal.h` | PROGMEM HTML/CSS/JS for the config page (plain-text `/temps` polling, no JSON on the wire to keep it light) |
| `src/telemetry.h/.cpp` | Status-enum derivation, NTP sync with stale-timestamp fallback, JSON build + HTTPS POST |

## Known prototype-stage shortcuts (per spec section 8)

- `WiFiClientSecure::setInsecure()` — no TLS certificate pinning yet.
- Fixed UTC-offset timezones only (no DST rules / IANA tz database) — fine
  for Uzbekistan and neighboring regions, all of which currently observe a
  single fixed offset year-round.
- AP `Termo-24-Config` is open (no password) so field technicians never need
  to know or type one — anyone in range during setup mode could connect,
  which is an accepted trade-off for this deployment but worth revisiting if
  the boiler rooms are in publicly accessible areas.
