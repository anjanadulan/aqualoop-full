#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define WIFI_SSID     "YOUR_WIFI"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define DEMO_MODE 1 // 1 = enable demo screens, 0 = disable

// OLED display settings
#define OLED_ADDR 0x3C
Adafruit_SSD1306 oled(128, 64, &Wire1, -1);
bool oledOk = false;
unsigned long lastOled = 0;

// Check if ADS is connected
bool adsPresent() {
  Wire.beginTransmission(0x48);
  return (Wire.endTransmission() == 0);
}

// Display a two-line message on the OLED
void oledMsg(const String &l1, const String &l2 = "") {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 20);  oled.println(l1);
  oled.setCursor(0, 36);  oled.println(l2);
  oled.display();
}

void showSplash() {
  if (!oledOk) return;
  for (int p = 0; p <= 100; p += 5) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(2);
    oled.setCursor(16, 12);
    oled.print("AQUALOOP");

    for (int x = 0; x < 128; x++) {
      int y = 36 + (int)(2.5 * sin((x + p * 3) * 0.12));
      oled.drawPixel(x, y, SSD1306_WHITE);
    }

    oled.drawRect(14, 50, 100, 8, SSD1306_WHITE);
    oled.fillRect(14, 50, p, 8, SSD1306_WHITE);
    oled.display();
    delay(50);
  }
}

void drawStatus(bool wifi, bool adsOk) {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  // Show WiFi connection status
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

  oled.setCursor(0, 52);
  if (adsOk) {
    oled.println("ADS1115: OK");
  } else {
    // Highlight error message
    oled.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    oled.println("ADS1115: ERROR!");
    oled.setTextColor(SSD1306_WHITE);
  }
  oled.display();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Initialize separate I2C connections 
  Wire.begin(17, 16);    // ADS
  Wire1.begin(8, 9);     // OLED

  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, true, false);
  Serial.printf("OLED init: %s\n", oledOk ? "ok" : "FAILED (check wiring / try address 0x3D)");

  showSplash();

#if DEMO_MODE
  Serial.println("Demo screens...");
  oledMsg("Starting...");                      delay(2000);
  oledMsg("ADS1115 NOT FOUND", "Check wiring"); delay(2500);
  oledMsg("Connecting WiFi", WIFI_SSID);        delay(2500);
  oledMsg("WiFi connected", "192.168.1.50");    delay(2500);
  drawStatus(false, true);                      delay(2500);
  drawStatus(true,  true);                      delay(2500);
  drawStatus(true,  false);                     delay(2500);
  drawStatus(false, false);                     delay(2500);
#endif

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("Live mode");
}

void loop() {
  // Update the display every second without using delay()
  if (millis() - lastOled > 1000) {
    lastOled = millis();

    // Check actual WiFi and ADS1115 connections
    bool wifi = (WiFi.status() == WL_CONNECTED);
    bool ads  = adsPresent();

    drawStatus(wifi, ads);
    Serial.printf("WiFi: %s | ADS1115: %s\n", wifi ? "connected" : "connecting", ads ? "OK" : "ERROR");
  }
}