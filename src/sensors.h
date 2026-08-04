#pragma once
#include <Arduino.h>

constexpr uint8_t MAX6675_SENSOR_COUNT = 12;
constexpr uint8_t MAX6675_SO_PIN = 18;
constexpr uint8_t MAX6675_SCK_PIN = 17;

// Fixed MAX6675 CS wiring in the exact order requested by the user.
extern const uint8_t MAX6675_CS_PINS[MAX6675_SENSOR_COUNT];

struct SensorReading
{
  uint8_t channel; // 1..12
  uint8_t csPin;
  float tempC;
  bool valid;
};

// Call once from setup(). Configures the fixed MAX6675 pin map.
void initSensors();

// Reads all 12 MAX6675 channels into `out`.
void readSensors(SensorReading out[MAX6675_SENSOR_COUNT]);

// Reads all channels and returns the hottest valid temperature.
// Returns false if no sensor produced a valid reading.
bool readHottestSensor(float &hottestC, uint8_t &hottestChannel);

// Legacy compatibility for the existing config portal. The old DS18B20-based
// entry points now expose the first two MAX6675 channels in a stable format.
// They are no longer used by the main telemetry loop.
constexpr uint8_t MAX_SENSORS = 2;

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
