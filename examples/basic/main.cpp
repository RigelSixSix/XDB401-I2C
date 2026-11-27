/*
 * XDB401 Sensor Library - Basic Example
 *
 * Created by Don Gibson
 * Greybeard Precision Studio
 * Copyright (c) 2026 Don Gibson, Greybeard Precision Studio
 * SPDX-License-Identifier: MIT
 *
 * You're welcome to use, modify, and share this code.
 * When distributing this code or substantial portions of it,
 * including modified versions or code incorporated into another
 * project, please retain this attribution and the licence notice.
 */
#include <Arduino.h>

#include "XDB401.h"

XDB401 sensor;

// Start the serial console and I2C bus before taking any measurements.
void setup() {
  Serial.begin(115200);
  if (!sensor.begin()) {
    Serial.println("I2C initialization failed");
    while (true) delay(1000);
  }
  Serial.println("Zeroing pressure: keep sensor at ambient pressure");
}

// Read and report one measurement. During zeroing, leave the sensor at ambient
// pressure; the library waits for 10 successful samples before returning Ok.
void loop() {
  static bool zeroAnnounced = false;
  XDB401::Measurement measurement;
  const XDB401::ReadResult result = sensor.read(measurement);
  if (result == XDB401::ReadResult::CommandNotAcknowledged) {
    Serial.println("Sensor did not acknowledge measurement command");
    delay(1000);
    return;
  }
  // Errors are reported and retried without printing invalid measurements.
  if (result == XDB401::ReadResult::RegisterReadFailed) {
    Serial.println("Sensor register read failed");
    delay(1000);
    return;
  }
  if (result == XDB401::ReadResult::Zeroing) {
    delay(50);
    return;
  }
  if (!zeroAnnounced) {
    Serial.println("Pressure zero set");
    zeroAnnounced = true;
  }

  Serial.printf("Pressure: %.2f kPa  Temperature: %.2f C\n",
                measurement.pressureKpa, measurement.temperatureC);
  delay(50);
}