/*
  07 - DS18B20 WATERPROOF TEMPERATURE PROBE
  Board : ESP32-S3
  Wiring: Red->3V3, Black->GND, Yellow(data)->GPIO15, 4.7k between data and 3V3
  Same logic as the final code:
    - "disconnected" or 85.0 C (startup value) is treated as NO READING
*/
#include <OneWire.h>
#include <DallasTemperature.h>

#define ONE_WIRE_PIN 15
OneWire oneWire(ONE_WIRE_PIN);

// Create the temperature sensor object and tell it to use that bus.
// The & means "pass the address of oneWire" (the library needs to use it).
DallasTemperature tempSensor(&oneWire);

float readTempC() {
  tempSensor.requestTemperatures();
  float c = tempSensor.getTempCByIndex(0);
  if (c == DEVICE_DISCONNECTED_C || c == 85.0) return NAN;
  return c;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  tempSensor.begin();
  tempSensor.setResolution(10);
  Serial.printf("DS18B20 devices found: %d\n", tempSensor.getDeviceCount());
}

void loop() {
  float t = readTempC();
  if (isnan(t)) {
    Serial.println("Temp: NO READING (check 4.7k pull-up, data wire on GPIO15, 3V3 power)");
  } else {
    Serial.printf("Temp: %.2f C\n", t);
  }
  delay(1000);
}
