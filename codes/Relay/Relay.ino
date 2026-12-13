#include <WiFi.h>
#include <Firebase_ESP_Client.h>

//RelayCtr
#define feedPin            39   // Inlet
#define filterPin          40   // Outlet
#define uvPin              41   // WaterPump
#define glassCleanerPin    42   // Uv

#define RELAY_ON  LOW
#define RELAY_OFF HIGH

//FloatSW
#define H_float 10
#define L_float 11

//TDS
#define TdsSensorPin 1    
#define VREF 3.3
#define ADC_RES 4096.0    
#define SCOUNT 30 


#define WIFI_SSID "1234"
#define WIFI_PASSWORD "mel1devaraj"

#define apiKey "AIzaSyAikKOdZGR4fIeydAEtxAApjdof0vb4GMc"
#define databaseURL "https://aqualoop-e26e9-default-rtdb.asia-southeast1.firebasedatabase.app"
#define USER_EMAIL "loopnode@gmail.com"
#define USER_PASSWORD "loop@1234"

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

  //Float
  pinMode(H_float, INPUT_PULLUP);
  pinMode(L_float, INPUT_PULLUP);

  //Set Pins
  pinMode(TdsSensorPin, INPUT);
  analogSetAttenuation(ADC_11db);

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
    
  }
  
  delay(1000);
}