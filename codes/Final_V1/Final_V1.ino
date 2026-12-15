#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "secrets.h"
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ph yellow wire
// tds green wire
// temp orange wire

//ADS
Adafruit_ADS1115 ads;

//Turbidity
const float CLEAR_VOLTS = 2.0;

//RelayCtr
#define feedPin            4   // Inlet
#define filterPin          5   // Outlet
#define pumpPin            6   // WaterPump
#define uvPin              7   // Uv

#define RELAY_ON  LOW
#define RELAY_OFF HIGH

//Level HCSR
#define trigF  39      
#define echoF  40        
#define trigG  41        
#define echoG  42

const float full  = 3.0;     // distance at 100%
const float empty = 11.0;    // distance at 0%;

//FloatSW
#define H_float 10
#define L_float 11
#include "automation.h"


//PH  - yellow wire
const float V7 = 2.500;   // module voltage in pH 7 buffer
const float V4 = 2.973;   // module voltage in pH 4 buffer

//Buzzer
#define BUZZER_PIN 14

//OLED
#define OLED_ADDR 0x3C
Adafruit_SSD1306 oled(128, 64, &Wire1, -1);

bool oledOk = false;
bool adsOk  = false;
unsigned long lastOled = 0;

////Flow sensor
//Flow sensor
#define FLOW_PIN 13
const float PULSES_PER_LITER = 450.0; 

volatile uint32_t flowPulses = 0;
portMUX_TYPE flowMux = portMUX_INITIALIZER_UNLOCKED;
float flowTotalLiters = 0;
unsigned long lastFlowMs = 0;

//DStemp
#define ONE_WIRE_PIN 15
OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature tempSensor(&oneWire);



FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

unsigned long sendDataPrevMillis = 0;
bool isAuto = false;
int lastLevelF = -1;
int lastLevelG = -1;

//Manual Relay
void manualControl() {
  if (!Firebase.ready()) return;
  if (!Firebase.RTDB.getString(&fbdo, "/system/mode")) return;

  String mode = fbdo.stringData();
  mode.toLowerCase();
  isAuto = (mode == "auto");
  autoFloatCheck(isAuto);
  if (mode != "manual") return;

  if (Firebase.RTDB.getBool(&fbdo, "/devices/inletValve")) {
    digitalWrite(feedPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/outletValve")) {
    digitalWrite(filterPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/uvaLight")) {
    digitalWrite(uvPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
  if (Firebase.RTDB.getBool(&fbdo, "/devices/waterPump")) {
    digitalWrite(pumpPin, fbdo.boolData() ? RELAY_ON : RELAY_OFF);
  }
}

//Sync auto relays
void syncAutoRelays() {
  static bool lastInlet = false;
  static bool lastPump = false;
  static bool synced = false;

  if (!isAuto) {
    synced = false;
    return;
  }
  if (!Firebase.ready()) return;

  bool outOk = true;
  if (!synced) {
    outOk = Firebase.RTDB.setBool(&fbdo, "/devices/outletValve", false);
  }
  if (!synced || inletOn != lastInlet) {
    if (Firebase.RTDB.setBool(&fbdo, "/devices/inletValve", inletOn)) {
      lastInlet = inletOn;
    }
  }
  if (!synced || pumpOn != lastPump) {
    bool pOk = Firebase.RTDB.setBool(&fbdo, "/devices/waterPump", pumpOn);
    bool uOk = Firebase.RTDB.setBool(&fbdo, "/devices/uvaLight", pumpOn);
    if (pOk && uOk) {
      lastPump = pumpOn;
    }
  }
  if (outOk && lastInlet == inletOn && lastPump == pumpOn) {
    synced = true;
  }
}

//Turbidity Calculation
float readVolts() {
  long sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += ads.readADC_SingleEnded(0);   // A0 - Turbidity sensor
    delay(2);
  }
  return ads.computeVolts(sum / 8);
}

float readTurbidity() {
  float volts = readVolts();
  // 0% = same as clear water, 100% = no light reaching the sensor
  float turbidity = (1.0 - volts / CLEAR_VOLTS) * 100.0;
  turbidity = constrain(turbidity, 0.0, 100.0);

  Serial.print("A0: ");
  Serial.print(volts, 3);
  Serial.print(" V, Turbidity: ");
  Serial.print(turbidity, 1);
  Serial.println(" %");
  return turbidity;
}

void uploadTurbidity(float turbidity) {
  if (!Firebase.ready()) return;
  if (Firebase.RTDB.setFloat(&fbdo, "/sensors/turbidityIndex", turbidity)) {
    Serial.println("Turbidity data sent successfully");
  } else {
    Serial.println("Write failed: " + fbdo.errorReason());
  }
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

//Upload Oercent
void uploadPercent() {
  int pF = readLevelPercent(trigF, echoF);
  delay(30);
  int pG = readLevelPercent(trigG, echoG);
  lastLevelF = pF;
  lastLevelG = pG;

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
  float sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += ads.computeVolts(ads.readADC_SingleEnded(1));  // A1 - TDS sensor
    delay(2);
  }
  float voltage = sum / 8.0;

  // Temperature compensation to 25°C
  float v = voltage / (1.0 + 0.02 * (waterTempC - 25.0));

  float tds = (133.42 * v * v * v
             - 255.86 * v * v
             + 857.39 * v) * 0.5;
  if (tds < 0) tds = 0;
  return tds;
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

//PH Calculation
float readPH() {
  float sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += ads.computeVolts(ads.readADC_SingleEnded(2));  // A2
    delay(2);
  }
  float voltage = (sum / 8.0) * (32.0 / 22.0);   // undo the divider

  Serial.printf("pH voltage: %.3f V\n", voltage);
  float ph = 7.0 + (V7 - voltage) / ((V4 - V7) / 3.0);
  return constrain(ph, 0.0, 14.0);
}


void uploadPhData(float phValue) {
  if (Firebase.ready()) {
    if (Firebase.RTDB.setFloat(&fbdo, "/sensors/ph", phValue)) {
      Serial.printf("Data sent successfully: pH %.2f\n", phValue);
    } else {
      Serial.printf("Database error: %s\n", fbdo.errorReason().c_str());
    }
  }
}


void beep(int ms) {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(ms);
  digitalWrite(BUZZER_PIN, LOW);
}


//OLED
// Two-line message for boot and errors
void oledMsg(const String &l1, const String &l2 = "") {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 20);  oled.println(l1);
  oled.setCursor(0, 36);  oled.println(l2);
  oled.display();
}

// Main status screen
void drawStatus() {
  if (!oledOk) return;
  bool wifi = (WiFi.status() == WL_CONNECTED);

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  // WiFi
  oled.setTextSize(1);
  oled.setCursor(0, 4);
  oled.println("WiFi");
  oled.setTextSize(2);
  oled.setCursor(0, 16);
  oled.println(wifi ? "Connected" : "Connecting");
  oled.setTextSize(1);
  oled.setCursor(0, 34);
  if (wifi) oled.println(WiFi.SSID().substring(0, 21));
  else      oled.println("Please wait...");

  // ADS1115
  oled.setCursor(0, 52);
  if (adsOk) {
    oled.println("ADS1115: OK");
  } else {
    oled.setTextColor(SSD1306_BLACK, SSD1306_WHITE);   // inverted = error
    oled.println("ADS1115: ERROR!");
    oled.setTextColor(SSD1306_WHITE);
  }

  oled.display();
}


//ADS check
bool adsPresent() {
  Wire.beginTransmission(0x48);
  return (Wire.endTransmission() == 0);
}

void waitForAds() {
  while (!ads.begin()) {
    adsOk = false;
    Serial.println("ADS1115 not found, check wiring");
    oledMsg("ADS1115 NOT FOUND", "Check wiring");
    beep(200);
    delay(800);
  }
  adsOk = true;
  digitalWrite(BUZZER_PIN, LOW);
  ads.setGain(GAIN_ONE);
}

void scanBus(TwoWire &bus, const char *name) {
  Serial.printf("Scanning %s...\n", name);
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    bus.beginTransmission(a);
    if (bus.endTransmission() == 0) { Serial.printf("  found 0x%02X\n", a); found++; }
  }
  if (!found) Serial.println("  nothing found");
}


// Flow Sensor 
void IRAM_ATTR flowISR() {
  portENTER_CRITICAL_ISR(&flowMux);
  flowPulses++;
  portEXIT_CRITICAL_ISR(&flowMux);
}

// Flow in L/min, using the real time since the last call
float readFlowLpm() {
  portENTER_CRITICAL(&flowMux);
  uint32_t pulses = flowPulses;
  flowPulses = 0;
  portEXIT_CRITICAL(&flowMux);

  unsigned long now = millis();
  float seconds = (now - lastFlowMs) / 1000.0;
  lastFlowMs = now;
  if (seconds <= 0) return 0;

  float liters = pulses / PULSES_PER_LITER;
  flowTotalLiters += liters;
  return liters / seconds * 60.0;
}

void uploadFlow(float lpm) {
  if (!Firebase.ready()) return;
  if (!Firebase.RTDB.setFloat(&fbdo, "/sensors/flowLpm", lpm)) {
    Serial.printf("Flow error: %s\n", fbdo.errorReason().c_str());
  }
  if (!Firebase.RTDB.setFloat(&fbdo, "/sensors/flowTotalL", flowTotalLiters)) {
    Serial.printf("Flow total error: %s\n", fbdo.errorReason().c_str());
  }
  Serial.printf("Flow: %.2f L/min, total %.2f L\n", lpm, flowTotalLiters);
}


//Temp
float readTempC() {
  tempSensor.requestTemperatures();
  float c = tempSensor.getTempCByIndex(0);
  if (c == DEVICE_DISCONNECTED_C || c == 85.0) {
    Serial.printf("Temp NO READING (raw=%.2f, devices=%d)\n", c, tempSensor.getDeviceCount());
    if (c == DEVICE_DISCONNECTED_C) tempSensor.begin();
    return NAN;
  }
  return c;
}

void uploadTemp(float tempC) {
  if (!Firebase.ready() || isnan(tempC)) return;
  if (Firebase.RTDB.setFloat(&fbdo, "/sensors/temperatureC", tempC)) {
    Serial.printf("Temp: %.2f C\n", tempC);
  } else {
    Serial.printf("Temp error: %s\n", fbdo.errorReason().c_str());
  }
}



void uploadFloats() {
  if (!Firebase.ready()) return;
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
}

void initPins() {
  //Relays OFF before OUTPUT to avoid boot glitch
  digitalWrite(feedPin, RELAY_OFF);
  digitalWrite(filterPin, RELAY_OFF);
  digitalWrite(pumpPin, RELAY_OFF);
  digitalWrite(uvPin, RELAY_OFF);

  pinMode(feedPin, OUTPUT);
  pinMode(filterPin, OUTPUT);
  pinMode(pumpPin, OUTPUT);
  pinMode(uvPin, OUTPUT);

  //HCSR
  pinMode(trigF, OUTPUT);
  pinMode(echoF, INPUT);
  pinMode(trigG, OUTPUT);
  pinMode(echoG, INPUT);

  //Float
  pinMode(H_float, INPUT_PULLUP);
  pinMode(L_float, INPUT_PULLUP);

  //Buzzer
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Wire.begin(17, 16);    // ADS1115
  Wire1.begin(8, 9);     // OLED
  scanBus(Wire,  "Wire (17/16)");
  scanBus(Wire1, "Wire1 (8/9)");

  //Flow
  pinMode(FLOW_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), flowISR, FALLING);

  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, true, false);
  Serial.printf("OLED init: %s\n", oledOk ? "ok" : "FAILED");
  oledMsg("Starting...");
  waitForAds();

  //temp
  tempSensor.begin();
  tempSensor.setResolution(10);
  Serial.printf("DS18B20 devices found: %d\n", tempSensor.getDeviceCount());
}

void initWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  oledMsg("Connecting WiFi", WIFI_SSID);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    if (!adsPresent()) {                       // ADS removed while connecting
      waitForAds();                            // shows the error until it's back
      oledMsg("Connecting WiFi", WIFI_SSID);   // then restore the message
    }
    delay(300);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected with IP : ");
  Serial.println(WiFi.localIP().toString());
  oledMsg("WiFi connected", WiFi.localIP().toString());
}

void initFirebase() {
  config.api_key = apiKey;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;
  config.database_url = databaseURL;

  config.timeout.serverResponse = 10 * 1000;
  Firebase.reconnectNetwork(true);
  fbdo.setResponseSize(2048);

  Serial.println("Starting Firebase...");
  Firebase.begin(&config, &auth);
  Firebase.setDoubleDigits(5);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  initPins();
  initWiFi();
  initFirebase();

  //start from clean point
  flowPulses = 0;
  lastFlowMs = millis();
}

void loop() {
  autoFloatCheck(isAuto);

  //OLED Update
  if (millis() - lastOled > 1000) {
    lastOled = millis();
    drawStatus();
    if (!adsPresent()) {
      autoStop();
      waitForAds();
    }
  }

  if (millis() - sendDataPrevMillis > 1000 || sendDataPrevMillis == 0) {
    sendDataPrevMillis = millis();

    static bool onlineSent = false;
    if (Firebase.ready()) {
      if (!onlineSent && Firebase.RTDB.setBool(&fbdo, "/system/esp32Online", true)) {
        onlineSent = true;
      }
      Firebase.RTDB.setInt(&fbdo, "/system/lastUpdate", millis());
    } else {
      onlineSent = false;
    }

    uploadFloats();
    manualControl();

    float tempC = readTempC();
    uploadTemp(tempC);

    float tdsValue = tdsCalculation(isnan(tempC) ? 25.0 : tempC);
    uploadTdsData((int)roundf(tdsValue));
    uploadPercent();

    float turbidity = readTurbidity();
    uploadTurbidity(turbidity);

    float phValue = readPH();
    uploadPhData(phValue);

    float flowLpm = readFlowLpm();
    uploadFlow(flowLpm);

    autoControl(isAuto, lastLevelG, lastLevelF, flowLpm, turbidity);
    syncAutoRelays();
  }

  delay(10);
}