#include "telemetry.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

static bool timeSynced = false;

TelemetryStatus computeStatus(float kirishC, float chiqishC)
{
  bool kirishOk = kirishC > -100.0f;
  bool chiqishOk = chiqishC > -100.0f;
  if (kirishOk && chiqishOk)
    return STATUS_OK;
  if (!kirishOk && !chiqishOk)
    return STATUS_BOTH_FAULT;
  if (!kirishOk)
    return STATUS_KIRISH_FAULT;
  return STATUS_CHIQISH_FAULT;
}

void syncTimeIfNeeded(int32_t tzOffsetSec)
{
  if (timeSynced)
    return;
  if (WiFi.status() != WL_CONNECTED)
    return;

  configTime(tzOffsetSec, 0, "pool.ntp.org", "time.google.com");

  struct tm timeinfo;
  // getLocalTime() polls internally; give it a short bounded wait rather
  // than blocking the whole main loop for long.
  if (getLocalTime(&timeinfo, 5000))
  {
    timeSynced = true;
  }
  // If it fails, timeSynced stays false and we'll retry on the next call —
  // currentUnixTime() will keep returning 0 in the meantime, and per the
  // fail-safe spec we still POST telemetry rather than skip the cycle.
}

time_t currentUnixTime()
{
  if (!timeSynced)
    return 0;
  time_t now;
  time(&now);
  return now;
}

int sendTelemetry(const DeviceConfig &cfg, float kirishC, float chiqishC)
{
  if (WiFi.status() != WL_CONNECTED)
    return -1;

  String url = String(cfg.api_url);
  bool isHttps = url.startsWith("https://");
  bool isHttp = url.startsWith("http://");
  if (!isHttps && !isHttp)
  {
    // Missing/unrecognized scheme — refuse rather than guess, since guessing
    // wrong reproduces exactly the TLS-ClientHello-against-plain-HTTP reset
    // this function exists to avoid.
    return -3;
  }

  TelemetryStatus status = computeStatus(kirishC, chiqishC);

  JsonDocument doc; // ArduinoJson v7 — auto-sized, no fixed capacity needed
  doc["device_id"] = cfg.device_uuid;
  doc["timestamp"] = (long)currentUnixTime(); // 0 if NTP never synced — spec-approved fallback
  doc["input_temp"] = serialized(String(kirishC, 2));
  doc["output_temp"] = serialized(String(chiqishC, 2));
  doc["status"] = (int)status;

  String payload;
  serializeJson(doc, payload);

  HTTPClient http;
  int httpCode;

  if (isHttps)
  {
    WiFiClientSecure client;
    client.setInsecure(); // prototype stage — no cert pinning, per spec section 8
    if (!http.begin(client, url))
      return -2;
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(8000);
    httpCode = http.POST(payload);
    http.end();
  }
  else
  {
    // Plain HTTP — a WiFiClientSecure here would send a TLS ClientHello to a
    // server that isn't speaking TLS at all, which the server sees as
    // garbage and resets the connection (the exact "Connection reset by
    // peer" / start_ssl_client failure this branch avoids).
    WiFiClient client;
    if (!http.begin(client, url))
      return -2;
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(8000);
    httpCode = http.POST(payload);
    http.end();
  }

  return httpCode;
}