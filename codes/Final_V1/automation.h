#pragma once
#include <Arduino.h>

//Auto limits
const int grayFillStart = 60;
const int grayFull = 90;
const int filteredLow = 30;
const float minFlow = 0.5;
const float maxTurbidity = 50.0;
const unsigned long pumpWarmup = 5000;

//Auto state
bool inletOn = false;
bool pumpOn = false;
bool pumpFault = false;
bool wasAuto = false;
unsigned long pumpStartMs = 0;

void setInlet(bool on) {
  inletOn = on;
  digitalWrite(feedPin, on ? RELAY_ON : RELAY_OFF);
}

void setPump(bool on) {
  pumpOn = on;
  digitalWrite(pumpPin, on ? RELAY_ON : RELAY_OFF);
  digitalWrite(uvPin, on ? RELAY_ON : RELAY_OFF);
  if (on) pumpStartMs = millis();
}

void autoStop() {
  setPump(false);
  setInlet(false);
  digitalWrite(filterPin, RELAY_OFF);
  Serial.println("Auto stop");
}

//Float check (run every loop)
void autoFloatCheck(bool isAuto) {
  if (!isAuto) {
    if (wasAuto) {
      setPump(false);
      setInlet(false);
      digitalWrite(filterPin, RELAY_OFF);
      pumpFault = false;
      wasAuto = false;
    }
    return;
  }

  if (!wasAuto) {
    digitalWrite(filterPin, RELAY_OFF);
    wasAuto = true;
  }

  if (pumpOn) {
    if (digitalRead(L_float)) {
      setPump(false);
      Serial.println("Low float triggered - pump OFF");
    } else if (digitalRead(H_float)) {
      setPump(false);
      Serial.println("High float triggered - pump OFF");
    }
  }
}

//Auto Control
void autoControl(bool isAuto, int grayPct, int filteredPct, float flowLpm, float turbidity) {
  if (!isAuto) return;

  bool lowFloat = digitalRead(L_float);
  bool highFloat = digitalRead(H_float);
  bool startPump = false;

  //Greywater fill
  if (!inletOn && grayPct >= 0 && grayPct < grayFillStart) {
    setInlet(true);
    Serial.println("Greywater low - inlet ON");
  } else if (inletOn && grayPct > grayFull) {
    setInlet(false);
    startPump = true;
    Serial.println("Greywater full - inlet OFF");
  }

  //Filtered tank check
  if (filteredPct >= 0 && filteredPct < filteredLow) {
    startPump = true;
  }

  if (startPump && !pumpOn && !pumpFault && !lowFloat && !highFloat) {
    setPump(true);
    Serial.println("Pump and UV ON");
  }

  //Flow & turbidity check while pump runs
  if (pumpOn) {
    if (lowFloat) {
      setPump(false);
      Serial.println("Low float triggered - pump OFF");
    } else if (highFloat) {
      setPump(false);
      Serial.println("High float triggered - pump OFF");
    } else if (millis() - pumpStartMs >= pumpWarmup) {
      if (flowLpm < minFlow) {
        setPump(false);
        pumpFault = true;
        Serial.println("Low flow - pump OFF");
      } else if (turbidity >= 0 && turbidity > maxTurbidity) {
        setPump(false);
        pumpFault = true;
        Serial.println("High turbidity - pump OFF");
      }
    }
  }
}
