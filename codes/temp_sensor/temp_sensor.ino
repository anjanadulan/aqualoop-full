const int sensorPin = A0;

void setup() {
  Serial.begin(9600);
}

void loop() {
  int reading = analogRead(sensorPin);

  // Convert the reading to voltage (5V reference, 10-bit ADC)
  float voltage = reading * 5.0 / 1024.0;

  // TMP36: 500 mV offset, 10 mV per degree C
  float tempC = (voltage - 0.5) * 100.0;
  float tempF = (tempC * 9.0 / 5.0) + 32.0;

  Serial.print("Temperature: ");
  Serial.print(tempC);
  Serial.print(" C  |  ");
  Serial.print(tempF);
  Serial.println(" F");

  delay(1000);
}
