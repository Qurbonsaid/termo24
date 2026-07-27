#include "sensors.h"

static OneWire oneWire(ONEWIRE_PIN);
static DallasTemperature sensors(&oneWire);
static unsigned long conversionStartedAt = 0;
static const unsigned long CONVERSION_TIME_MS = 750; // 12-bit resolution

void initSensors() {
  sensors.begin();
  sensors.setResolution(12);
  sensors.setWaitForConversion(false); // non-blocking mode for main loop
}

int scanSensors(DetectedSensor out[MAX_SENSORS]) {
  for (int i = 0; i < MAX_SENSORS; i++) {
    out[i].valid = false;
  }

  sensors.begin(); // re-scan bus in case devices changed
  int count = sensors.getDeviceCount();
  if (count > MAX_SENSORS) count = MAX_SENSORS;

  sensors.setWaitForConversion(true); // blocking OK here — only used in config mode
  sensors.requestTemperatures();

  for (int i = 0; i < count; i++) {
    DeviceAddress addr;
    if (sensors.getAddress(addr, i)) {
      memcpy(out[i].rom, addr, 8);
      out[i].tempC = sensors.getTempC(addr);
      out[i].valid = true;
    }
  }

  sensors.setWaitForConversion(false); // restore non-blocking mode
  return count;
}

void requestConversionAsync() {
  sensors.requestTemperatures();
  conversionStartedAt = millis();
}

bool isConversionReady() {
  return (millis() - conversionStartedAt) >= CONVERSION_TIME_MS;
}

float readByRom(const uint8_t rom[8]) {
  return sensors.getTempC((uint8_t *)rom);
}
