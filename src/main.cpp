/*
DG November 2026
Simple sketch to inteface the XDB401 Pressure/Temperature transducer via I2C

*/
#include <Arduino.h>

#include "XDB401.h"

XDB401 sensor;

void setup() {
  Serial.begin(115200);
  if (!sensor.begin()) {
    Serial.println("I2C initialization failed");
    while (true) delay(1000);
  }
}

void loop() {
  XDB401::Measurement measurement;
  const XDB401::ReadResult result = sensor.read(measurement);
  if (result == XDB401::ReadResult::CommandNotAcknowledged) {
    Serial.println("Sensor did not acknowledge measurement command");
    delay(1000);
    return;
  }
  if (result == XDB401::ReadResult::RegisterReadFailed) {
    Serial.println("Sensor register read failed");
    delay(1000);
    return;
  }

  Serial.printf("Pressure: %.2f kPa  Temperature: %.2f C\n",
                measurement.pressureKpa, measurement.temperatureC);
  delay(50);
}