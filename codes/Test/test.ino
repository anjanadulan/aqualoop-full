
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

Adafruit_ADS1115 ads;

const float CLEAR_VOLTS = 2.0;

float readVolts() {
  long sum = 0;
  for (int i = 0; i < 20; i++) {
    sum += ads.readADC_SingleEnded(0);   // A0 - Turbidity sensor
    delay(5);
  }
  return ads.computeVolts(sum / 20);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Wire.begin(17, 16);   // SDA, SCL pins

  while (!ads.begin()) {
    Serial.println("ADS1115 not found, check wiring");
    delay(1000);
  }
  ads.setGain(GAIN_ONE);
}

void loop() {
  float volts = readVolts();

  // 0% = same as clear water, 100% = no light reaching the sensor
  float turbidity = (1.0 - volts / CLEAR_VOLTS) * 100.0;
  turbidity = constrain(turbidity, 0.0, 100.0);

  Serial.print("A0: ");
  Serial.print(volts, 3);
  Serial.print(" V, Turbidity: ");
  Serial.print(turbidity, 1);
  Serial.println(" %");

  delay(1000);
}