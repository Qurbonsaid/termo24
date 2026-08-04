#include "sensors.h"

#include <math.h>

static float readThermistorC()
{
  analogSetPinAttenuation(NTC_SENSOR_PIN, ADC_11db);
  pinMode(NTC_SENSOR_PIN, INPUT);

  uint32_t totalMillivolts = 0;
  constexpr uint8_t SAMPLE_COUNT = 8;
  for (uint8_t i = 0; i < SAMPLE_COUNT; ++i)
  {
    totalMillivolts += analogReadMilliVolts(NTC_SENSOR_PIN);
    delayMicroseconds(200);
  }

  float millivolts = (float)totalMillivolts / (float)SAMPLE_COUNT;
  float vccMillivolts = 3300.0f;

  if (millivolts <= 0.0f)
    return -127.0f;

  float thermistorOhms = 0.0f;
  if (NTC_THERMISTOR_TO_VCC)
  {
    // Wiring: 3.3V -> NTC -> ADC pin -> fixed resistor -> GND
    if (millivolts >= vccMillivolts - 1.0f)
      thermistorOhms = 1000000.0f;
    else
      thermistorOhms = NTC_FIXED_RESISTOR_OHMS * (vccMillivolts / millivolts - 1.0f);
  }
  else
  {
    // Wiring: 3.3V -> fixed resistor -> ADC pin -> NTC -> GND
    thermistorOhms = NTC_FIXED_RESISTOR_OHMS * (millivolts / (vccMillivolts - millivolts));
  }

  if (thermistorOhms <= 0.0f || thermistorOhms > 1000000.0f)
    return -127.0f;

  float nominalKelvin = NTC_NOMINAL_TEMPERATURE_C + 273.15f;
  float invTempKelvin = (1.0f / nominalKelvin) + (1.0f / NTC_BETA) * logf(thermistorOhms / NTC_NOMINAL_RESISTANCE_OHMS);
  float tempKelvin = 1.0f / invTempKelvin;
  float tempC = tempKelvin - 273.15f;

  Serial.printf("[ntc] adc=%u mV=%.1f R=%.1f temp=%.2fC\n", (unsigned)analogRead(NTC_SENSOR_PIN), millivolts, thermistorOhms, tempC);

  if (!isfinite(tempC))
    return -127.0f;

  return tempC;
}

void initSensors()
{
  analogSetPinAttenuation(NTC_SENSOR_PIN, ADC_11db);
  pinMode(NTC_SENSOR_PIN, INPUT);
  Serial.printf("[ntc] init pin=%u count=1 fixed=%.0f beta=%.0f wiring=%s\n", (unsigned)NTC_SENSOR_PIN, NTC_FIXED_RESISTOR_OHMS, NTC_BETA, NTC_THERMISTOR_TO_VCC ? "VCC-NTC-ADC-R-GND" : "VCC-R-ADC-NTC-GND");
}

void readSensors(SensorReading out[NTC_SENSOR_COUNT])
{
  float tempC = readThermistorC();
  out[0].channel = 1;
  out[0].pin = NTC_SENSOR_PIN;
  out[0].tempC = tempC;
  out[0].valid = tempC > -100.0f;
}

bool readHottestSensor(float &hottestC, uint8_t &hottestChannel)
{
  SensorReading reading[NTC_SENSOR_COUNT];
  readSensors(reading);

  if (!reading[0].valid)
  {
    hottestC = -127.0f;
    hottestChannel = 0;
    return false;
  }

  hottestC = reading[0].tempC;
  hottestChannel = 1;
  return true;
}

int scanSensors(DetectedSensor out[MAX_SENSORS])
{
  SensorReading reading[NTC_SENSOR_COUNT];
  readSensors(reading);

  out[0].valid = reading[0].valid;
  out[0].tempC = reading[0].tempC;
  memset(out[0].rom, 0, sizeof(out[0].rom));
  out[0].rom[0] = reading[0].channel;
  out[0].rom[1] = reading[0].pin;

  return MAX_SENSORS;
}

void requestConversionAsync()
{
  // NTC readings are instantaneous on demand.
}

bool isConversionReady()
{
  return true;
}

float readByRom(const uint8_t rom[8])
{
  if (rom[0] != 1)
    return -127.0f;

  return readThermistorC();
}
