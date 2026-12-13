
 /*03 - FLOAT SWITCHES
  Wiring: H_float (filtered tank)  : GPIO10 <-> GND
          L_float (greywater tank) : GPIO11 <-> GND
  Pins use INPUT_PULLUP:
    HIGH (1) = switch OPEN   (not connected to GND)
    LOW  (0) = switch CLOSED (connected to GND)*/
//The final code uploads digitalRead() as it is (1 = HIGH).
//Move each float by hand and watch the values change.

#define H_float 10 //filtered tank 
#define L_float 11 //greywater tank

int lastH = -1, lastL = -1;
unsigned long lastPrint = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);
  pinMode(H_float, INPUT_PULLUP);
  pinMode(L_float, INPUT_PULLUP);
  Serial.println("Float switch test started");
}

void loop() {
  // 1 = HIGH = switch OPEN   (not touching GND)
  // 0 = LOW  = switch CLOSED (connected to GND)
  int h = digitalRead(H_float);
  int l = digitalRead(L_float);

  bool changed = (h != lastH) || (l != lastL);
  if (changed || millis() - lastPrint > 1000) {
    lastPrint = millis();
    lastH = h;
    lastL = l;
    Serial.printf("H_float (filtered)  = %d  %s\n", h, h ? "HIGH / switch OPEN" : "LOW / switch CLOSED");
    Serial.printf("L_float (greywater) = %d  %s\n", l, l ? "HIGH / switch OPEN" : "LOW / switch CLOSED");
    if (changed) Serial.println("   ^^^ CHANGED");
    Serial.println("---");
  }
  delay(20); // short pause (20 ms)
}
