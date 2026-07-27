# Termo 24 Module Firmware

ESP32-S3-DevKitC-1 firmware for smart boiler-room ("katyolniy") monitoring
across Termez City. Reads two DS18B20 probes, shows readings on a 16x2 I2C
LCD, and POSTs telemetry over HTTPS every 5 minutes.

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
4. Under "Sensorlarni aniqlash", both detected DS18B20 probes are listed with
   their live temperature (updates ~1x/second). Touch one probe with your
   hand and watch which reading climbs, then mark it KIRISH or CHIQISH
   accordingly (a probe's role is no longer hardcoded by ROM address — this
   is decided per-installation, since there's no way to guarantee which
   physical probe gets which factory ROM ahead of time).
5. Save. The device writes everything to NVS and reboots into normal
   operation.

## File layout

| File | Responsibility |
|---|---|
| `src/main.cpp` | setup()/loop() state machine — boot sequence, non-blocking sensor polling, Wi-Fi watchdog, telemetry timer |
| `src/config.h/.cpp` | `DeviceConfig` struct + NVS (`Preferences`) load/save, ROM hex <-> bytes helpers |
| `src/sensors.h/.cpp` | DS18B20 bus wrapper — blocking scan (config mode only) + non-blocking request/read (normal operation) |
| `src/display.h/.cpp` | 16x2 LCD wrapper, temp-line formatting, non-blocking "internetga ulanmagan!" blink, splash-skip-if-fast logic |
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
