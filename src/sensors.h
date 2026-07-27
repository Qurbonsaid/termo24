#pragma once
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#define ONEWIRE_PIN 4
#define MAX_SENSORS 2

struct DetectedSensor {
  uint8_t rom[8];
  float tempC;
  bool valid; // false if this slot wasn't populated (bus had <2 devices)
};

// Call once from setup(). Initializes the OneWire bus + DallasTemperature lib
// and sets 12-bit resolution with non-blocking conversion mode.
void initSensors();

// Scans the bus and returns up to MAX_SENSORS detected devices with their
// current temperature. Used during AP config mode for interactive
// KIRISH/CHIQISH selection. Blocking call — only used in config mode, not in
// the main telemetry loop.
int scanSensors(DetectedSensor out[MAX_SENSORS]);

// Non-blocking: kicks off a temperature conversion on the whole bus.
// DS18B20 12-bit conversion takes ~750ms; call this, then check
// isConversionReady() before calling readByRom().
void requestConversionAsync();

// Returns true once ~750ms have elapsed since requestConversionAsync().
bool isConversionReady();

// Reads the last-converted temperature for a specific ROM address.
// Returns DEVICE_DISCONNECTED_C (-127.0) if the device didn't respond.
float readByRom(const uint8_t rom[8]);
