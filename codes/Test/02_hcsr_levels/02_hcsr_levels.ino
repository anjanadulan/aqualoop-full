
/*
  HC-SR04 Tank Level Testing
  Board: ESP32-S3

  Filtered water sensor:
  TRIG -> GPIO 4
  ECHO -> GPIO 5

  Greywater sensor:
  TRIG -> GPIO 6
  ECHO -> GPIO 7

  Both sensors use a voltage divider on the ECHO pin.
  Full tank = 3 cm
  Empty tank = 11 cm
*/

#define trigF 4
#define echoF 5
#define trigG 6
#define echoG 7

// Set the distance for full and empty tank levels
const float full = 3.0;
const float empty = 11.0;

// Get the distance measured by the ultrasonic sensor
float readDistanceCm(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  // Send a short signal to measure the distance
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  // Read the returning signal
  unsigned long duration = pulseIn(echoPin, HIGH, 30000);

  // Return -1 if no signal is received
  if (duration == 0) return -1;

  // Convert the signal time into distance in cm
  return (duration * 0.0343f) / 2.0f;
}

// Convert the measured distance into a percentage
int toPercent(float cm) {
  float pct = ((empty - cm) / (empty - full)) * 100.0f;

  return constrain((int)roundf(pct), 0, 100);
}

// Display the tank name, distance and water level
void report(const char *name, float cm) {
  Serial.printf("%-10s ", name);

  // Show an error if the sensor does not respond
  if (cm < 0) {
    Serial.println("NO ECHO (check wiring / divider)");
    return;
  }

  // Print the distance and water level percentage
  Serial.printf("%.1f cm -> %d%%", cm, toPercent(cm));

  // Warn if the water level is below the expected range
  if (cm > empty) Serial.print("  DANGER (beyond 11 cm)");

  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Set sensor pins as input and output
  pinMode(trigF, OUTPUT);
  pinMode(echoF, INPUT);

  pinMode(trigG, OUTPUT);
  pinMode(echoG, INPUT);

  Serial.println("HC-SR04 level test started");
}

void loop() {
  // Read the filtered water tank level
  float f = readDistanceCm(trigF, echoF);

  delay(30);

  // Read the greywater tank level
  float g = readDistanceCm(trigG, echoG);

  // Display both tank readings
  report("Filtered", f);
  report("Greywater", g);

  Serial.println("---");

  // Wait before taking the next readings
  delay(1000);
}
