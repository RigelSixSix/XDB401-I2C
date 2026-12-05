/*
 * XDB401 Sensor Library - Basic Example
 *
 * Created by Don Gibson
 * Greybeard Precision Studio
 * Copyright (c) 2026 Don Gibson, Greybeard Precision Studio
 * SPDX-License-Identifier: MIT
 * Please include this notice in derived works.
 *
 * You're welcome to use, modify, and share this code.
 * When distributing this code or substantial portions of it,
 * including modified versions, or code incorporated into another
 * project, please retain this attribution and the licence notice.
 */
#include <Arduino.h>
#include <XDB401.h>


// Only useful when viewing the data on the Arduino serial plotter...
// Choose the startup format: 0 for console text or 1 for plotter data.
// Send c or p over serial to CHANGE THE OUTPUT AT RUNTIME.
#ifndef XDB401_EXAMPLE_PLOTTER
#define XDB401_EXAMPLE_PLOTTER 0
#endif

// Set to 0 to hide temperature if its scale obscures pressure changes.
#ifndef XDB401_PLOT_TEMPERATURE
#define XDB401_PLOT_TEMPERATURE 1
#endif

#if XDB401_EXAMPLE_PLOTTER != 0 && XDB401_EXAMPLE_PLOTTER != 1
#error "XDB401_EXAMPLE_PLOTTER must be 0 or 1"
#endif
#if XDB401_PLOT_TEMPERATURE != 0 && XDB401_PLOT_TEMPERATURE != 1
#error "XDB401_PLOT_TEMPERATURE must be 0 or 1"
#endif
//
// Plotter config stuff complete

// Additional wait after each read, and wait between error messages, in ms.
enum : unsigned long {
  SAMPLE_DELAY_MS = 50,
  ERROR_DELAY_MS = 1000
};
// Match the full scale and temperature correction to your sensor.
constexpr float SENSOR_FULL_SCALE_KPA = 200.0f;
constexpr float SENSOR_TEMPERATURE_OFFSET_C = XDB401_TEMPERATURE_OFFSET_C;
// This sensor has a wide noise center, so filtering and hysteresis help stabilize readings.
// Adjust smoothing and zero flicker for your application. Larger windows
// smooth more but respond more slowly. Thresholds can hide realtme fast pressure changes.
constexpr unsigned int PRESSURE_AVERAGE_SAMPLES = 10; // 1 to 100
constexpr float PRESSURE_LEAVE_ZERO_KPA = 0.10f;
constexpr float PRESSURE_RETURN_TO_ZERO_KPA = 0.05f; // Must not exceed leave threshold.

XDB401 sensor;

// Process commands before starting the next sensor conversion. The reference
// must be at ambient pressure before a new calibration is requested.
void handleSerialCommands(bool &zeroAnnounced, bool &plotterOutput) {
  while (Serial.available() > 0) {
    const int command = Serial.read();
    if (command < 0) break;
    if (command == '\r' || command == '\n') continue;
    if (command == 'z' || command == 'Z') {
      sensor.zero();
      zeroAnnounced = false;
      Serial.println("Zeroing pressure: keep sensor at ambient pressure");
    } else if (command == 'p' || command == 'P') {
      plotterOutput = true;
      Serial.println("Arduino serial plotter output selected");
    } else if (command == 'c' || command == 'C') {
      plotterOutput = false;
      Serial.println("Console output selected");
    } else {
      Serial.println("Unknown command; send c, p, or z");
    }
  }
}

// Start the serial console and I2C bus before taking any measurements.
void setup() {
  Serial.begin(115200);
  if (!sensor.configureSensor(SENSOR_FULL_SCALE_KPA, SENSOR_TEMPERATURE_OFFSET_C)) {
    Serial.println("Invalid sensor configuration");
    while (true) delay(ERROR_DELAY_MS);
  }
  if (!sensor.configureFilter(PRESSURE_AVERAGE_SAMPLES, PRESSURE_LEAVE_ZERO_KPA,
                              PRESSURE_RETURN_TO_ZERO_KPA)) {
    Serial.println("Invalid pressure filter configuration");
    while (true) delay(ERROR_DELAY_MS);
  }
  if (!sensor.begin()) {
    Serial.println("I2C initialization failed");
    while (true) delay(ERROR_DELAY_MS);
  }
  Serial.println("Zeroing pressure: keep sensor at ambient pressure");
  Serial.println("Send c for console, p for plotter, or z to zero pressure");
}

// Read and report one measurement. During zeroing, leave the sensor at ambient
// pressure; the library waits for 10 successful samples before returning Ok.
void loop() {
  static bool zeroAnnounced = false;
  static bool plotterOutput = XDB401_EXAMPLE_PLOTTER != 0;
  handleSerialCommands(zeroAnnounced, plotterOutput);
  XDB401::Measurement measurement;
  const XDB401::ReadResult result = sensor.read(measurement);
  if (result == XDB401::ReadResult::CommandNotAcknowledged) {
    Serial.println("Sensor did not acknowledge measurement command");
    delay(ERROR_DELAY_MS);
    return;
  }
  // Errors are reported and retried without printing invalid measurements.
  if (result == XDB401::ReadResult::RegisterReadFailed) {
    Serial.println("Sensor register read failed");
    delay(ERROR_DELAY_MS);
    return;
  }
  if (result == XDB401::ReadResult::Zeroing) {
    delay(SAMPLE_DELAY_MS);
    return;
  }
  if (!zeroAnnounced) {
    Serial.println("Pressure zero set");
    zeroAnnounced = true;
  }

  // The raw value is the latest zero-adjusted sample; the filtered value
  // uses the weighted average and zero deadband described by the library.
  if (plotterOutput) {
#if XDB401_PLOT_TEMPERATURE
    Serial.printf("Raw_kPa:%.3f,Filtered_kPa:%.3f,Temperature_C:%.2f\n",
                  measurement.pressureRawKpa, measurement.pressureKpa,
                  measurement.temperatureC);
#else
    Serial.printf("Raw_kPa:%.3f,Filtered_kPa:%.3f\n",
                  measurement.pressureRawKpa, measurement.pressureKpa);
#endif
  } else {
    Serial.printf("Raw: %.2f kPa  Filtered: %.1f kPa  Temperature: %.2f C\n",
                  measurement.pressureRawKpa, measurement.pressureKpa,
                  measurement.temperatureC);
  }
  delay(SAMPLE_DELAY_MS);
}