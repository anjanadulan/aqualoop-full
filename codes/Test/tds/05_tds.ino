#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// Temperature sensor settings
#define USE_TEMP_PROBE 1
#define ONE_WIRE_PIN 15

// Initialize sensor objects
Adafruit_ADS1115 ads;
OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature tempSensor(&oneWire);

// Calculate TDS in ppm
float tdsCalculation(float waterTempC, float &voltageOut) {
  float sum = 0;

  // Take 10 voltage readings from ADS1
  for (int i = 0; i < 10; i++) {
    sum += ads.computeVolts(ads.readADC_SingleEnded(1));
    delay(10);
  }

  // Calculate average voltage
  float voltage = sum / 10.0;
  voltageOut = voltage;

  // Adjust voltage based on water temperature
  float v = voltage / (1.0 + 0.02 * (waterTempC - 25.0));

  // Convert voltage to TDS (ppm)
  return (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5;
}

// Wait until ADS connection
void waitForAds() {
  while (!ads.begin()) {
    Serial.println("ADS1115 not found, check wiring");
    delay(1000);
  }

  ads.setGain(GAIN_ONE); // Set ADC range to 4.096 V
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(17, 16); // SDA and SCL pins
  waitForAds();

  #if USE_TEMP_PROBE
  tempSensor.begin();
  tempSensor.setResolution(10);
#endif

  Serial.println("TDS test started");
}

void loop() {
  float tempC = 25.0;

  // Read water temp
#if USE_TEMP_PROBE
  tempSensor.requestTemperatures();
  float t = tempSensor.getTempCByIndex(0);

  // Use measured temp
  if (t != DEVICE_DISCONNECTED_C && t != 85.0) tempC = t;
  else Serial.println("(temp probe not found, using 25 C)");
#endif

  // Calculate TDS and get voltage
  float volts;
  float ppm = tdsCalculation(tempC, volts);

  Serial.printf("TDS voltage=%.3f V  temp=%.1f C  TDS=%.0f ppm\n", volts, tempC, ppm);

  Serial.println("Tip: dry probe in air should read ~0 ppm; tap water usually 50-400 ppm");

  delay(1000);
}