#include "sensors.h"

const uint8_t MAX6675_CS_PINS[MAX6675_SENSOR_COUNT] = {1, 2, 3, 4, 5, 6, 7, 15, 16, 10, 11, 14};

static float readChannel(uint8_t channel)
{
  if (channel >= MAX6675_SENSOR_COUNT)
    return -127.0f;

  uint8_t csPin = MAX6675_CS_PINS[channel];
  uint16_t raw = 0;

  digitalWrite(csPin, LOW);
  delayMicroseconds(1);

  for (int bit = 15; bit >= 0; --bit)
  {
    digitalWrite(MAX6675_SCK_PIN, HIGH);
    delayMicroseconds(1);
    raw <<= 1;
    if (digitalRead(MAX6675_SO_PIN))
      raw |= 1;
    digitalWrite(MAX6675_SCK_PIN, LOW);
    delayMicroseconds(1);
  }

  digitalWrite(csPin, HIGH);

  // Bit 2 goes high on thermocouple open/fault. MAX6675 is 12-bit, so the
  // reported temperature increments by 0.25 C.
  if (raw & 0x0004)
    return -127.0f;

  return ((raw >> 3) & 0x0FFF) * 0.25f;
}

void initSensors()
{
  pinMode(MAX6675_SCK_PIN, OUTPUT);
  digitalWrite(MAX6675_SCK_PIN, LOW);

  pinMode(MAX6675_SO_PIN, INPUT_PULLUP);

  for (uint8_t i = 0; i < MAX6675_SENSOR_COUNT; ++i)
  {
    pinMode(MAX6675_CS_PINS[i], OUTPUT);
    digitalWrite(MAX6675_CS_PINS[i], HIGH);
  }
}

void readSensors(SensorReading out[MAX6675_SENSOR_COUNT])
{
  for (uint8_t i = 0; i < MAX6675_SENSOR_COUNT; ++i)
  {
    float tempC = readChannel(i);
    out[i].channel = i + 1;
    out[i].csPin = MAX6675_CS_PINS[i];
    out[i].tempC = tempC;
    out[i].valid = tempC > -100.0f;
  }
}

bool readHottestSensor(float &hottestC, uint8_t &hottestChannel)
{
  SensorReading readings[MAX6675_SENSOR_COUNT];
  readSensors(readings);

  bool found = false;
  hottestC = -127.0f;
  hottestChannel = 0;

  for (uint8_t i = 0; i < MAX6675_SENSOR_COUNT; ++i)
  {
    if (!readings[i].valid)
      continue;

    if (!found || readings[i].tempC > hottestC)
    {
      found = true;
      hottestC = readings[i].tempC;
      hottestChannel = readings[i].channel;
    }
  }

  return found;
}

int scanSensors(DetectedSensor out[MAX_SENSORS])
{
  SensorReading readings[MAX6675_SENSOR_COUNT];
  readSensors(readings);

  for (uint8_t i = 0; i < MAX_SENSORS; ++i)
  {
    out[i].valid = false;
  }

  for (uint8_t i = 0; i < MAX_SENSORS; ++i)
  {
    const SensorReading &reading = readings[i];
    out[i].tempC = reading.tempC;
    out[i].valid = reading.valid;
    memset(out[i].rom, 0, sizeof(out[i].rom));
    out[i].rom[0] = reading.channel;
    out[i].rom[1] = reading.csPin;
  }

  return MAX_SENSORS;
}

void requestConversionAsync()
{
  // MAX6675 readings are instantaneous on demand, so the legacy async API is
  // just a compatibility no-op.
}

bool isConversionReady()
{
  return true;
}

float readByRom(const uint8_t rom[8])
{
  uint8_t channel = rom[0];
  if (channel == 0 || channel > MAX6675_SENSOR_COUNT)
    return -127.0f;

  return readChannel(channel - 1);
}
