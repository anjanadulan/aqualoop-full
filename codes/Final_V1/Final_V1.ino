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

const float fullF  = 3.0;    // filtered distance at 100%
const float emptyF = 11.0;   // filtered distance at 0%
const float fullG  = 3.0;    // greywater distance at 100%
const float emptyG = 11.0;   // greywater distance at 0%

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
int adsMissCount = 0;
unsigned long lastOled = 0;

////Flow sensor
//Flow sensor
#define FLOW_PIN 13
const float PULSES_PER_LITER = 450.0; 

volatile uint32_t flowPulses = 0;
portMUX_TYPE flowMux = portMUX_INITIALIZER_UNLOCKED;
unsigned long lastFlowMs = 0;

//DStemp
#define ONE_WIRE_PIN 15
OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature tempSensor(&oneWire);



FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

unsigned long sendDataPrevMillis = 0;
const unsigned long FB_OFFLINE_TIMEOUT_MS = 5000;
unsigned long lastFbOkMs = 0;
bool manualOfflineStopped = false;
bool isAuto = false;
int lastLevelF = -1;
int lastLevelG = -1;
float lastDistF = -1;
float lastDistG = -1;
unsigned long lastDurF = 0;
unsigned long lastDurG = 0;

void allRelaysOff() {
  digitalWrite(feedPin,   RELAY_OFF);
  digitalWrite(filterPin, RELAY_OFF);
  digitalWrite(pumpPin,   RELAY_OFF);
  digitalWrite(uvPin,     RELAY_OFF);
}

//Manual Relay
void manualControl() {
  bool fbSynced = false;

  if (WiFi.status() == WL_CONNECTED && Firebase.ready() &&
      Firebase.RTDB.getString(&fbdo, "/system/mode")) {
    String mode = fbdo.stringData();
    mode.toLowerCase();
    isAuto = (mode == "auto");
    autoFloatCheck(isAuto);

    if (mode != "manual") {
      fbSynced = true;
    } else if (Firebase.RTDB.getJSON(&fbdo, "/devices")) {
      FirebaseJson &dev = fbdo.jsonObject();
      FirebaseJsonData d;
      if (dev.get(d, "inletValve"))  digitalWrite(feedPin,   d.boolValue ? RELAY_ON : RELAY_OFF);
      if (dev.get(d, "outletValve")) digitalWrite(filterPin, d.boolValue ? RELAY_ON : RELAY_OFF);
      if (dev.get(d, "uvaLight"))    digitalWrite(uvPin,     d.boolValue ? RELAY_ON : RELAY_OFF);
      if (dev.get(d, "waterPump"))   digitalWrite(pumpPin,   d.boolValue ? RELAY_ON : RELAY_OFF);
      fbSynced = true;
    }
  }

  if (fbSynced) {
    lastFbOkMs = millis();
    manualOfflineStopped = false;
  } else if (!isAuto && (millis() - lastFbOkMs >= FB_OFFLINE_TIMEOUT_MS)) {
    allRelaysOff();
    if (!manualOfflineStopped) {
      manualOfflineStopped = true;
      Serial.println("Firebase offline in MANUAL - all relays OFF");
    }
  }
}

//Upload all telemetry & sync auto relays
void uploadAll(float tempC, int tdsPpm, float turbidity, float phValue, float flowLpm) {
  static bool onlineSent = false;
  static bool lastInlet = false;
  static bool lastPump = false;
  static bool autoSynced = false;

  if (!isAuto) autoSynced = false;
  if (!Firebase.ready()) {
    onlineSent = false;
    return;
  }

  if (!onlineSent && Firebase.RTDB.setBool(&fbdo, "/system/esp32Online", true)) {
    onlineSent = true;
  }
  Firebase.RTDB.setInt(&fbdo, "/system/lastUpdate", millis());

  Firebase.RTDB.setBool(&fbdo, "/tanks/filtered/highFloat", digitalRead(H_float));
  Firebase.RTDB.setBool(&fbdo, "/tanks/greywater/lowFloat", digitalRead(L_float));
  if (lastLevelF >= 0) Firebase.RTDB.setInt(&fbdo, "/tanks/filtered/levelPercent", lastLevelF);
  if (lastLevelG >= 0) Firebase.RTDB.setInt(&fbdo, "/tanks/greywater/levelPercent", lastLevelG);

  Firebase.RTDB.setFloat(&fbdo, "/sensors/temperatureC", tempC);
  if (adsOk) {
    Firebase.RTDB.setInt(&fbdo, "/sensors/tdsPpm", tdsPpm);
    Firebase.RTDB.setFloat(&fbdo, "/sensors/turbidityIndex", turbidity);
    Firebase.RTDB.setFloat(&fbdo, "/sensors/ph", phValue);
  }
  Firebase.RTDB.setFloat(&fbdo, "/sensors/flowLpm", flowLpm);

  if (isAuto) {
    bool outOk = true;
    if (!autoSynced) {
      outOk = Firebase.RTDB.setBool(&fbdo, "/devices/outletValve", false);
    }
    if (!autoSynced || inletOn != lastInlet) {
      if (Firebase.RTDB.setBool(&fbdo, "/devices/inletValve", inletOn)) {
        lastInlet = inletOn;
      }
    }
    if (!autoSynced || pumpOn != lastPump) {
      bool pOk = Firebase.RTDB.setBool(&fbdo, "/devices/waterPump", pumpOn);
      bool uOk = Firebase.RTDB.setBool(&fbdo, "/devices/uvaLight", pumpOn);
      if (pOk && uOk) {
        lastPump = pumpOn;
      }
    }
    if (outOk && lastInlet == inletOn && lastPump == pumpOn) {
      autoSynced = true;
    }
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

//Filtered chamber level
int readFilteredLevel() {
  digitalWrite(trigF, LOW);
  delayMicroseconds(2);
  digitalWrite(trigF, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigF, LOW);

  unsigned long duration = pulseIn(echoF, HIGH, 30000);
  lastDurF = duration;
  if (duration < 115) {  // 0 = no echo, <115 us (<2 cm) = noise glitch
    lastDistF = -1;
    return -1;
  }

  lastDistF = (duration * 0.0343f) / 2.0f;
  float pct = ((emptyF - lastDistF) / (emptyF - fullF)) * 100.0f;
  return constrain((int)roundf(pct), 0, 100);
}

//Greywater chamber level
int readGreywaterLevel() {
  digitalWrite(trigG, LOW);
  delayMicroseconds(2);
  digitalWrite(trigG, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigG, LOW);

  unsigned long duration = pulseIn(echoG, HIGH, 30000);
  lastDurG = duration;
  if (duration < 115) {  // 0 = no echo, <115 us (<2 cm) = noise glitch
    lastDistG = -1;
    return -1;
  }

  lastDistG = (duration * 0.0343f) / 2.0f;
  float pct = ((emptyG - lastDistG) / (emptyG - fullG)) * 100.0f;
  return constrain((int)roundf(pct), 0, 100);
}

//Read both tank levels
void readLevels() {
  lastLevelF = readFilteredLevel();
  delay(40);
  lastLevelG = readGreywaterLevel();
}



//TDS Calculation
float tdsCalculation() {
  float sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += ads.computeVolts(ads.readADC_SingleEnded(1));  // A1 - TDS sensor
    delay(2);
  }
  float v = sum / 8.0;

  float tds = (133.42 * v * v * v
             - 255.86 * v * v
             + 857.39 * v) * 0.5;
  if (tds < 0) tds = 0;
  return tds;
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
  adsMissCount = 0;
  digitalWrite(BUZZER_PIN, LOW);
  ads.setGain(GAIN_ONE);
}

void checkAds() {
  if (adsPresent()) {
    adsMissCount = 0;
    if (!adsOk && ads.begin()) {
      ads.setGain(GAIN_ONE);
      adsOk = true;
      digitalWrite(BUZZER_PIN, LOW);
      Serial.println("ADS1115 recovered");
    }
  } else {
    adsMissCount++;
    if (adsMissCount >= 3) {
      if (adsOk) {
        adsOk = false;
        autoStop();
        Serial.println("ADS1115 lost - auto stopped");
      }
      beep(100);
    }
  }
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
  return liters / seconds * 60.0;
}


//Temp
float readTempC() {
  tempSensor.requestTemperatures();
  return tempSensor.getTempCByIndex(0);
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

  config.timeout.serverResponse = 3 * 1000;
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
  lastFbOkMs = millis();
}

//Print all outputs to Serial
void printStatus(float tempC, int tdsPpm, float turbidity, float phValue, float flowLpm) {
  bool inOn  = (digitalRead(feedPin)   == RELAY_ON);
  bool outOn = (digitalRead(filterPin) == RELAY_ON);
  bool pmpOn = (digitalRead(pumpPin)   == RELAY_ON);
  bool uvOn  = (digitalRead(uvPin)     == RELAY_ON);

  Serial.println("______________________________");
  Serial.printf("Mode: %s | WiFi: %s | FB: %s | ADS: %s | Fault: %s\n",
    isAuto ? "AUTO" : "MANUAL",
    WiFi.status() == WL_CONNECTED ? "OK" : "OFF",
    Firebase.ready() ? "OK" : "OFF",
    adsOk ? "OK" : "ERR",
    pumpFault ? "YES" : "NO");
  Serial.printf("Filtered  : %d%% (%.1f cm / %lu us) | H_float: %d\n",
    lastLevelF, lastDistF, lastDurF, digitalRead(H_float));
  Serial.printf("Greywater : %d%% (%.1f cm / %lu us) | L_float: %d\n",
    lastLevelG, lastDistG, lastDurG, digitalRead(L_float));
  Serial.printf("Temp: %.2f C | TDS: %d ppm | Turb: %.1f%% | pH: %.2f | Flow: %.2f L/min\n",
    tempC, tdsPpm, turbidity, phValue, flowLpm);
  Serial.printf("Relays -> Inlet: %s | Outlet: %s | Pump: %s | UV: %s\n",
    inOn ? "ON" : "OFF", outOn ? "ON" : "OFF", pmpOn ? "ON" : "OFF", uvOn ? "ON" : "OFF");
  Serial.println();
  }

void loop() {
  autoFloatCheck(isAuto);

  //OLED Update
  if (millis() - lastOled > 1000) {
    lastOled = millis();
    checkAds();
    drawStatus();
  }

  if (millis() - sendDataPrevMillis >= 500 || sendDataPrevMillis == 0) {
    sendDataPrevMillis = millis();

    manualControl();
    readLevels();

    float tempC = readTempC();
    int tdsPpm = adsOk ? (int)roundf(tdsCalculation()) : 0;
    float turbidity = adsOk ? readTurbidity() : -1.0;
    float phValue = adsOk ? readPH() : -1.0;
    float flowLpm = readFlowLpm();

    autoControl(isAuto, lastLevelG, lastLevelF, flowLpm, turbidity);
    uploadAll(tempC, tdsPpm, turbidity, phValue, flowLpm);

    printStatus(tempC, tdsPpm, turbidity, phValue, flowLpm);
  }

  delay(10);
}