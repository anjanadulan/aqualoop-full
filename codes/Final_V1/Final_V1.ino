#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "secrets.h"
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

//ADS
Adafruit_ADS1115 ads;

//Turbidity
const float CLEAR_VOLTS = 2.0;

//RelayCtr
#define feedPin            39   // Inlet
#define filterPin          40   // Outlet
#define uvPin              41   // WaterPump
#define glassCleanerPin    42   // Uv

#define RELAY_ON  LOW
#define RELAY_OFF HIGH

//Level HCSR
#define trigF  4           
#define echoF  5           
#define trigG  6           
#define echoG  7  

const float full  = 3.0;     // distance at 100%
const float empty = 11.0;    // distance at 0%;

//FloatSW
#define H_float 10
#define L_float 11

//TDS
#define TdsSensorPin 1    
#define VREF 3.3
#define ADC_RES 4096.0    
#define SCOUNT 30 


FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

unsigned long sendDataPrevMillis = 0;
int timestamp = 0;

//Manual Relay
void manualControl() {
  if (!Firebase.ready()) return;
  if (!Firebase.RTDB.getString(&fbdo, "/system/mode")) return;

  String mode = fbdo.stringData();
  mode.toLowerCase();
  if (mode != "manual") return;

  if (Firebase.RTDB.getBool(&fbdo, "/devices/inletValve")) {
    digitalWrite(feedPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/outletValve")) {
    digitalWrite(filterPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/uvaLight")) {
    digitalWrite(glassCleanerPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/waterPump")) {
    digitalWrite(uvPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
}

//Turbidity Calculation
float readVolts() {
  long sum = 0;
  for (int i = 0; i < 20; i++) {
    sum += ads.readADC_SingleEnded(0);   // A0 - Turbidity sensor
    delay(5);
  }
  return ads.computeVolts(sum / 20);
}

//Read PErcent
int readLevelPercent(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duration = pulseIn(echoPin, HIGH, 30000);  // 30 ms timeout (~5 m)
  if (duration == 0) return -1;  // No echo received

  float distanceCm = (duration * 0.0343f) / 2.0f;
  float pct = ((empty - distanceCm) / (empty - full)) * 100.0f;
  return constrain((int)roundf(pct), 0, 100);
}

void printLevel(const char* name, int pct) {
  Serial.print(name);
  if (pct < 0) {
    Serial.print("no echo");
  } else {
    Serial.print(pct);
    Serial.print('%');
  }
}

//Upload Oercent
void uploadPercent() {
  int pF = readLevelPercent(trigF, echoF);
  delay(30);
  int pG = readLevelPercent(trigG, echoG);

  if (!Firebase.ready()) return;

  if (pF >= 0 && !Firebase.RTDB.setInt(&fbdo, "/tanks/filtered/levelPercent", pF)) {
    Serial.printf("Filtered level error: %s\n", fbdo.errorReason().c_str());
  }
  if (pG >= 0 && !Firebase.RTDB.setInt(&fbdo, "/tanks/greywater/levelPercent", pG)) {
    Serial.printf("Greywater level error: %s\n", fbdo.errorReason().c_str());
  }
  Serial.printf("Levels -> Filtered: %d%%, Greywater: %d%%\n", pF, pG);
}



//TDS Calculation
float tdsCalculation(float waterTempC = 25.0) {
  uint32_t mvSum = 0;
  for (int i = 0; i < 10; i++) {
    mvSum += analogReadMilliVolts(TdsSensorPin);  // calibrated reading on ESP32
    delay(10);
  }
  float voltage = (mvSum / 10.0) / 1000.0;

  // Temperature compensation to 25°C
  float v = voltage / (1.0 + 0.02 * (waterTempC - 25.0));

  return (133.42 * v * v * v
        - 255.86 * v * v
        + 857.39 * v) * 0.5;
}

//Upload TDS Values
void uploadTdsData(int ppmValue) {
  if (Firebase.ready()) {
    if (Firebase.RTDB.setInt(&fbdo, "/sensors/tdsPpm", ppmValue)) {
      Serial.printf("Data sent successfully: %d ppm\n", ppmValue);
    } else {
      Serial.printf("Database error: %s\n", fbdo.errorReason().c_str());
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  //HCSR
  pinMode(trigF, OUTPUT);
  pinMode(echoF, INPUT);
  pinMode(trigG, OUTPUT);
  pinMode(echoG, INPUT);

  //Float
  pinMode(H_float, INPUT_PULLUP);
  pinMode(L_float, INPUT_PULLUP);

  //Set Pins
  pinMode(TdsSensorPin, INPUT);
  analogSetAttenuation(ADC_11db);

  Wire.begin(17, 16);   // SDA, SCL pins
  while (!ads.begin()) {
    Serial.println("ADS1115 not found, check wiring");
    delay(1000);
  }
  ads.setGain(GAIN_ONE);

  pinMode(feedPin, OUTPUT);
  pinMode(filterPin, OUTPUT);
  pinMode(uvPin, OUTPUT);
  pinMode(glassCleanerPin, OUTPUT);
  
  digitalWrite(feedPin, RELAY_OFF);
  digitalWrite(filterPin, RELAY_OFF);
  digitalWrite(uvPin, RELAY_OFF);
  digitalWrite(glassCleanerPin, RELAY_OFF);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected with IP : ");
  Serial.println(WiFi.localIP().toString());

  config.api_key = apiKey;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;
  config.database_url = databaseURL;

  config.timeout.serverResponse = 10 * 1000;
  Firebase.reconnectNetwork(true);
  fbdo.setResponseSize(2048);

  Serial.println("Starting Firebase...");
  Firebase.begin(&config,&auth);
  Firebase.setDoubleDigits(5);
  
}

void loop() {
  if(Firebase.ready() && (millis() - sendDataPrevMillis > 1000 || sendDataPrevMillis == 0 )){
    sendDataPrevMillis = millis();
    
    Firebase.RTDB.setInt(&fbdo, "/system/lastUpdate", millis());

    bool highFloat = digitalRead(H_float);
    bool lowFloat = digitalRead(L_float);

     

    if (Firebase.RTDB.setBool(&fbdo, "/tanks/filtered/highFloat", highFloat)) {
      Serial.print("Filtaration H_Float triggered : ");
      Serial.println(highFloat);
    } else {
      Serial.println("Write failed: " + fbdo.errorReason());
    }

    if (Firebase.RTDB.setBool(&fbdo, "/tanks/greywater/lowFloat", lowFloat)) {
      Serial.print("Filtaration L_Float triggered : ");
      Serial.println(lowFloat);
    } else {
      Serial.println("Write failed: " + fbdo.errorReason());
    }

    //Manual
    manualControl();

    //TDS
    float tdsValue = tdsCalculation();
    uploadTdsData(tdsValue);
    uploadPercent();

    //Turbidity
    float volts = readVolts();
    // 0% = same as clear water, 100% = no light reaching the sensor
    float turbidity = (1.0 - volts / CLEAR_VOLTS) * 100.0;
    turbidity = constrain(turbidity, 0.0, 100.0);

    Serial.print("A0: ");
    Serial.print(volts, 3);
    Serial.print(" V, Turbidity: ");
    Serial.print(turbidity, 1);
    Serial.println(" %");

    if (Firebase.RTDB.setFloat(&fbdo, "/sensors/turbidityIndex", turbidity)) {
      Serial.println("Turbidity data sent successfully");
    } else {
      Serial.println("Write failed: " + fbdo.errorReason());
    }


  }
  
  delay(1000);
}