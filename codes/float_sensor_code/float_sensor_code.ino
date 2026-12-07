
const int floatSwitch = 2;
const int led = 13;

void setup() {
  pinMode(floatSwitch, INPUT_PULLUP);
  pinMode(led, OUTPUT);

  Serial.begin(9600);
}

void loop() {
  int waterLevel = digitalRead(floatSwitch);

  if (waterLevel == LOW) {
    digitalWrite(led, HIGH);
    Serial.println("Water level reached!");
  }
  else {
    digitalWrite(led, LOW);
    Serial.println("Water level is low");
  }

  delay(500);
}
