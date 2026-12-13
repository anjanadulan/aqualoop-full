//TDS Calculation
float tdsCalculation(float waterTempC = 25.0) {
  float sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += ads.computeVolts(ads.readADC_SingleEnded(1));  // A1 - TDS sensor
    delay(10);
  }
  float voltage = sum / 10.0;

  // Temperature compensation to 25°C
  float v = voltage / (1.0 + 0.02 * (waterTempC - 25.0));

  return (133.42 * v * v * v
        - 255.86 * v * v
        + 857.39 * v) * 0.5;
}