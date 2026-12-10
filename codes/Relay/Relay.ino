#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>

#define WIFI_SSID     "YOUR_WIFI"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define API_KEY       "YOUR_API_KEY"
#define DATABASE_URL  "https://aqualoop-e26e9-default-rtdb.asia-southeast1.firebasedatabase.app/"
#define USER_EMAIL    "device@example.com"
#define USER_PASSWORD "device_password"

// Most relay modules are active LOW. Swap these if yours is active HIGH.
#define RELAY_ON  LOW
#define RELAY_OFF HIGH

struct Relay {
  const char *key;
  uint8_t pin;
};

Relay relays[] = {
  {"inletValve",  15},
  {"outletValve", 16},
  {"uvaLight",    17},
  {"waterPump",   18},
};

FirebaseData stream;
FirebaseAuth auth;
FirebaseConfig config;
bool needRestart = false;

void setRelay(const Relay &r, bool on) {
  digitalWrite(r.pin, on ? RELAY_ON : RELAY_OFF);
  Serial.printf("%s -> %s\n", r.key, on ? "ON" : "OFF");
}

void streamCallback(FirebaseStream data) {
  String path = data.dataPath();

  if (data.dataType() == "json") {            // first load, or several keys at once
    FirebaseJson *json = data.to<FirebaseJson *>();
    FirebaseJsonData result;
    for (Relay &r : relays) {
      json->get(result, r.key);
      if (result.success) setRelay(r, result.to<bool>());
    }
  } else if (data.dataType() == "boolean") {  // a single key changed
    for (Relay &r : relays) {
      if (path == String("/") + r.key) setRelay(r, data.to<bool>());
    }
  }
}

void streamTimeoutCallback(bool timeout) {
  if (timeout) Serial.println("Stream timeout, resuming...");
  if (!stream.httpConnected()) {
    Serial.printf("Stream error: %s\n", stream.errorReason().c_str());
  }
}

void startStream() {
  if (!Firebase.RTDB.beginStream(&stream, "/devices")) {
    Serial.printf("Stream failed: %s\n", stream.errorReason().c_str());
    return;
  }
  Firebase.RTDB.setStreamCallback(&stream, streamCallback, streamTimeoutCallback);
}

void setup() {
  Serial.begin(115200);

  for (Relay &r : relays) {
    digitalWrite(r.pin, RELAY_OFF);   // set level first to avoid a click at boot
    pinMode(r.pin, OUTPUT);
  }

  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;
  config.token_status_callback = tokenStatusCallback;

  Firebase.reconnectNetwork(true);
  Firebase.begin(&config, &auth);

  startStream();
}

void loop() {
  Firebase.ready();   // keeps the auth token fresh

  // Fail safe: close both valves if WiFi drops, so the tank can't overflow or drain
  if (WiFi.status() != WL_CONNECTED) {
    if (!needRestart) {
      setRelay(relays[0], false);
      setRelay(relays[1], false);
      needRestart = true;
    }
  } else if (needRestart && Firebase.ready()) {
    needRestart = false;
    startStream();    // reloads the current values
  }
}