// CONTAINER 1 - WARNING when distance <= 4 cm
const int trigPin = 9;
const int echoPin = 10;
const int buzzerPin = 8;
const int ledPin = 7;

const float CONTAINER_HEIGHT = 20.0;  // cm
const float WARN_DISTANCE = 4.0;      // cm

float getDistance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000); // timeout 30ms
  if (duration == 0) return -1;                  // no reading
  return duration * 0.0343 / 2.0;
}

void setup() {
  Serial.begin(9600);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(ledPin, OUTPUT);
}

void loop() {
  float distance = getDistance();

  if (distance < 0) {
    Serial.println("Container 1: No reading");
    delay(500);
    return;
  }

  // 0 cm = 100%, 20 cm = 0%
  distance = constrain(distance, 0, CONTAINER_HEIGHT);
  float percentage = (CONTAINER_HEIGHT - distance) / CONTAINER_HEIGHT * 100.0;

  Serial.print("Container 1 | Distance: ");
  Serial.print(distance, 1);
  Serial.print(" cm | Level: ");
  Serial.print(percentage, 0);
  Serial.println(" %");

  if (distance <= WARN_DISTANCE) {
    Serial.println("WARNING: Container 1 is almost FULL!");
    digitalWrite(ledPin, HIGH);
    digitalWrite(buzzerPin, HIGH);
  } else {
    digitalWrite(ledPin, LOW);
    digitalWrite(buzzerPin, LOW);
  }

  delay(500);
}