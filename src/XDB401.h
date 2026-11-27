/*
 * XDB401 Sensor Library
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
#ifndef XDB401_H
#define XDB401_H

#include <stdint.h>

// Set these pins here, or define them for the whole build with compiler flags.
#ifndef XDB401_SDA_PIN
#define XDB401_SDA_PIN 8
#endif

#ifndef XDB401_SCL_PIN
#define XDB401_SCL_PIN 9
#endif

// This offset was measured for one sensor; calibrate it for your own device.
constexpr float XDB401_TEMPERATURE_OFFSET_C = 8.7f;

// ESP32 Arduino driver for an XDB401 I2C pressure/temperature sensor.
class XDB401 {
public:
  // Values are meaningful only after read() returns Ok.
  struct Measurement {
    float pressureKpa;
    float temperatureC;
  };

  enum class ReadResult {
    Ok,                       // Both values are ready.
    Zeroing,                  // More successful readings are needed to set zero.
    CommandNotAcknowledged,   // The measurement command was not acknowledged.
    RegisterReadFailed        // A data register could not be read.
  };

  // Initialize the I2C bus and restart calibration. Returns false if the bus
  // could not be initialized. Keep the sensor at ambient pressure for the
  // first 10 successful reads after each call.
  bool begin();

  // Start one measurement, wait 50 ms, and read pressure and temperature.
  // Ok returns pressure averaged over 10 readings, with newer readings
  // weighted most, minus the startup zero. Values within +/-0.05 kPa of zero
  // are reported as zero. Zeroing means more successful reads are needed;
  // on any result other than Ok, measurement is left unchanged.
  ReadResult read(Measurement &measurement);

private:
  static constexpr uint8_t PRESSURE_WINDOW_SIZE = 10;

  // Read one byte using a register-address write followed by a separate read.
  bool readRegister(uint8_t reg, uint8_t &value);
  // Store one sample and calculate the linearly weighted moving average.
  float filteredPressure(float pressureKpa);

  float pressureReadings[PRESSURE_WINDOW_SIZE] = {};
  uint8_t pressureNext = 0;
  uint8_t pressureCount = 0;
  float pressureZeroKpa = 0.0f;
  bool pressureZeroSet = false;
};

#endif
