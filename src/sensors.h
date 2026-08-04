#pragma once
#include <Arduino.h>

constexpr uint8_t NTC_SENSOR_COUNT = 1;
constexpr uint8_t NTC_SENSOR_PIN = 32;

// Default NTC divider calibration. Adjust if your thermistor or fixed resistor
// values differ from the common 10k NTC + 10k pull-down layout.
constexpr float NTC_FIXED_RESISTOR_OHMS = 10000.0f;
constexpr float NTC_NOMINAL_RESISTANCE_OHMS = 10000.0f;
constexpr float NTC_NOMINAL_TEMPERATURE_C = 25.0f;
constexpr float NTC_BETA = 3950.0f;
constexpr bool NTC_THERMISTOR_TO_VCC = true;

struct SensorReading
{
  uint8_t channel; // 1..1
  uint8_t pin;
  float tempC;
  bool valid;
};

// Call once from setup(). Configures the NTC analog pin.
void initSensors();

// Reads the NTC sensor into `out`.
void readSensors(SensorReading out[NTC_SENSOR_COUNT]);

// Reads the single sensor and returns the temperature.
// Returns false if the reading looks invalid.
bool readHottestSensor(float &hottestC, uint8_t &hottestChannel);

// Legacy compatibility for the existing config portal. The old DS18B20-based
// entry points now expose the single NTC reading in a stable format.
// They are no longer used by the main telemetry loop.
constexpr uint8_t MAX_SENSORS = 1;

struct DetectedSensor
{
  uint8_t rom[8];
  float tempC;
  bool valid;
};

int scanSensors(DetectedSensor out[MAX_SENSORS]);
void requestConversionAsync();
bool isConversionReady();
float readByRom(const uint8_t rom[8]);
