
#include <Wire.h>

#define BUZZER_PIN 14

// Turn the buzzer on for the given time
void beep(int ms) {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(ms);
  digitalWrite(BUZZER_PIN, LOW);
}

// Check whether the ADS1115 is connected
bool adsPresent() {
  Wire.beginTransmission(0x48);
  return (Wire.endTransmission() == 0);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Set the buzzer pin as an output
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Start I2C communication with the ADS1115
  Wire.begin(17, 16);

  // Play three short beeps when the system starts
  Serial.println("Buzzer test: 3 short beeps");

  for (int i = 0; i < 3; i++) {
    beep(100);
    delay(150);
  }

  // Display instructions in the Serial Monitor
  Serial.println("Now watching the ADS1115. Unplug it to hear the alarm.");
  Serial.println("Commands: s = short, l = long, e = error pattern");
}

void loop() {

  // Check for commands entered through the Serial Monitor
  while (Serial.available()) {
    char c = Serial.read();

    if (c == 's') beep(100);
    else if (c == 'l') beep(800);
    else if (c == 'e') {
      beep(200);
      delay(100);
      beep(200);
      delay(100);
      beep(600);
    }
  }

  // Check the ADS1115 connection every second
  static unsigned long lastCheck = 0;
  static bool wasOk = true;

  if (millis() - lastCheck > 1000) {
    lastCheck = millis();

    bool ok = adsPresent();

    // Sound an alarm if the ADS1115 is disconnected
    if (!ok) {
      Serial.println("ADS1115 NOT FOUND -> buzzing");
      beep(200);
    }

    // Inform when the ADS1115 is connected again
    else if (!wasOk) {
      Serial.println("ADS1115 detected again -> silent");
    }

    wasOk = ok;
  }
}
