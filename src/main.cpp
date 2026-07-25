#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// WiFi Configuration
const char *ssid = "WiFi SSID";
const char *password = "WiFi PASS";

// HTTPS API Staging Endpoints
const char *api_url = "https://<your-server-url>";
const char *api_key = "<your-server-api-key";

// Pins Mapping
#define ONE_WIRE_BUS 4 // 2 Termostatlar ham 1 ta pinda
#define I2C_SDA 8      // LCD ekran drayverini SDA pini
#define I2C_SCL 9      // LCD ekran drayverini SCL pini

// Timing Tracking Variables
unsigned long last_poll_time = 0;
const unsigned long poll_interval = 10000; // API post update interval (10 seconds)

// Initialize Drivers
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Hardcoded explicit device arrays matching target hardware signatures
DeviceAddress sensor_kirish;
DeviceAddress sensor_chiqish;

bool kirish_ready = false;
bool chiqish_ready = false;

void postDataToServer(float t_in, float t_out)
{
  if (WiFi.status() != WL_CONNECTED)
    return;

  HTTPClient http;

  // Format query parameters explicitly with 2 decimal places for backend parsing
  String request_url = String(api_url) + "?apiKey=" + String(api_key) +
                       "&in=" + String(t_in, 2) +
                       "&out=" + String(t_out, 2);

  http.begin(request_url);
  int httpCode = http.GET();

  if (httpCode > 0)
  {
    Serial.printf("[HTTP] GET Success, Code: %d\n", httpCode);
  }
  else
  {
    Serial.printf("[HTTP] GET Failed, Error: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}

void setup()
{
  Serial.begin(115200);

  // Setup Hardware Buses
  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("Sensorlar ulash");

  sensors.begin();

  // Set resolution to 12-bit for maximum accuracy (0.0625°C steps), matching 2 decimal precision
  sensors.setResolution(12);

  int count = sensors.getDeviceCount();

  // Explicitly match unique hardware ROM addresses dynamically to hardcoded positions
  for (int i = 0; i < count; i++)
  {
    DeviceAddress addr;
    if (sensors.getAddress(addr, i))
    {
      if (addr[6] == 0x00 && addr[7] == 0xD2)
      {
        memcpy(sensor_kirish, addr, 8);
        kirish_ready = true;
      }
      else if (addr[6] == 0x00 && addr[7] == 0x8C)
      {
        memcpy(sensor_chiqish, addr, 8);
        chiqish_ready = true;
      }
    }
  }

  // Network initialization
  lcd.clear();
  lcd.print("WiFi ulanmoqda.");

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }

  lcd.clear();
}

void loop()
{
  sensors.requestTemperatures();

  float t_in = 0.0;
  float t_out = 0.0;

  // Render Kirish (Input) Data Array Row 1
  lcd.setCursor(0, 0);
  if (kirish_ready)
  {
    float r_in = sensors.getTempC(sensor_kirish);
    if (r_in != DEVICE_DISCONNECTED_C)
    {
      t_in = r_in;
      lcd.printf("KIRISH:  %.2f C ", t_in); // Adjusted space width layout tracking for 16-char max display limit
    }
    else
    {
      lcd.print("KIRISH:  XATOLIK");
    }
  }
  else
  {
    lcd.print("KIRISH:  XATOLIK");
  }

  // Render Chiqish (Output) Data Array Row 2
  lcd.setCursor(0, 1);
  if (chiqish_ready)
  {
    float r_out = sensors.getTempC(sensor_chiqish);
    if (r_out != DEVICE_DISCONNECTED_C)
    {
      t_out = r_out;
      lcd.printf("CHIQISH: %.2f C ", t_out); // Adjusted space width layout tracking for 16-char max display limit
    }
    else
    {
      lcd.print("CHIQISH: XATOLIK");
    }
  }
  else
  {
    lcd.print("CHIQISH: XATOLIK");
  }

  // Periodically send data using non-blocking hardware countdown blocks
  unsigned long current_time = millis();
  if (current_time - last_poll_time >= poll_interval)
  {
    last_poll_time = current_time;
    postDataToServer(t_in, t_out);
  }
}
