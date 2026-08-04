#pragma once
#include <Arduino.h>
#include "config.h"

enum TelemetryStatus
{
  STATUS_OK = 1,
  STATUS_SENSOR_FAULT = 2,
};

// Derives the status enum from the hottest MAX6675 reading.
TelemetryStatus computeStatus(float hottestC);

// Attempts a one-shot NTP sync using the device's configured UTC offset.
// Call once after Wi-Fi connects (and periodically it's safe to re-call —
// it's cheap and non-blocking beyond the configTime() call itself).
void syncTimeIfNeeded(int32_t tzOffsetSec);

// Returns the current Unix timestamp, or 0 if NTP has never successfully
// synced (per the fail-safe spec: still send telemetry with a stale/zero
// timestamp rather than skipping the upload).
time_t currentUnixTime();

// Builds and POSTs the telemetry JSON payload over HTTPS.
// Uses WiFiClientSecure::setInsecure() (no certificate pinning) as
// specified for this prototype stage. Returns the HTTP status code, or a
// negative HTTPClient error code on transport failure.
int sendTelemetry(const DeviceConfig &cfg, float hottestC, uint8_t hottestChannel);
