/*
  09 - 4 RELAY CHANNELS
  a relay controls the power you distribute 
  esp32 tells the rely to open or close
*/
#define feedPin            39   // Inlet
#define filterPin          40   // Outlet
#define uvPin              41   // WaterPump
#define glassCleanerPin    42   // Uv

#define RELAY_ON  LOW
#define RELAY_OFF HIGH

const int relayPins[4] = {feedPin, filterPin, uvPin, glassCleanerPin};
const char *relayNames[4] = {"1 feedPin (Inlet)", "2 filterPin (Outlet)", "3 uvPin (WaterPump)", "4 glassCleanerPin (Uv)"};
bool relayState[4] = {false, false, false, false};

void setRelay(int i, bool on) {
  relayState[i] = on;
  //change esp pin statts
  digitalWrite(relayPins[i], on ? RELAY_ON : RELAY_OFF);
  //mention what changes
  Serial.printf("Relay %s -> %s\n", relayNames[i], on ? "ON" : "OFF");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  //set every relay as an output and force all relays to off first
  //so that nothing switches on by accident when the ESP32 boots up
  for (int i = 0; i < 4; i++) {
    pinMode(relayPins[i], OUTPUT);
    digitalWrite(relayPins[i], RELAY_OFF);
  }

  Serial.println("Relay test: startup sequence");

  //call setRelay() to switch each relay on and off in sequence
  for (int i = 0; i < 4; i++) {
    setRelay(i, true);
    delay(1500);
    setRelay(i, false);
    delay(500);
  }
  Serial.println("Sequence done. Send 1-4 to toggle, a = all ON, o = all OFF");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c >= '1' && c <= '4') {
      int i = c - '1';
      setRelay(i, !relayState[i]);
    } else if (c == 'a') {
      for (int i = 0; i < 4; i++) setRelay(i, true);
    } else if (c == 'o') {
      for (int i = 0; i < 4; i++) setRelay(i, false);
    }
  }
}
