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

// Set I2C pins here
#ifndef XDB401_SDA_PIN
#define XDB401_SDA_PIN 8
#endif

#ifndef XDB401_SCL_PIN
#define XDB401_SCL_PIN 9
#endif

// Default correction was measured for one sensor, not the whole product line, so adjust as needed
constexpr float XDB401_TEMPERATURE_OFFSET_C = 8.7f;

// ESP32 Arduino driver for an XDB401 I2C pressure/temperature sensor.
class XDB401 {
public:
  // Maximum window size limits memory use to 400 bytes per sensor.
  static constexpr unsigned int MAX_PRESSURE_WINDOW_SIZE = 100;

  // Values are meaningful only after read() returns Ok.
  struct Measurement {
    float pressureKpa;     // Filtered, zero-adjusted pressure, with deadband.
    float temperatureC;
    float pressureRawKpa;  // Latest zero-adjusted sample, without filtering or deadband.
  };

  enum class ReadResult {
    Ok,                       // All measurement values are ready.
    Zeroing,                  // More successful readings are needed to set zero.
    CommandNotAcknowledged,   // The measurement command was not acknowledged.
    RegisterReadFailed        // A data register could not be read.
  };

  // Initialize the I2C bus and restart calibration. Returns false if the bus
  // could not be initialized. Keep the sensor at ambient pressure for the
  // first 10 successful reads after each call.
  bool begin();

  // Set the sensor full scale in kPa and temperature correction in Celsius.
  // The full scale must be positive and small enough for weighted sums;
  // both values must be finite. Defaults are 200 kPa and 8.7 C. On success,
  // restarts zero calibration; invalid settings leave the state unchanged.
  bool configureSensor(float fullScaleKpa, float temperatureOffsetC);

  // Set the per-sensor averaging window and hysteresis thresholds in kPa.
  // Window: 1..100 samples. Thresholds must be finite and nonnegative, with
  // returnToZeroKpa <= leaveZeroKpa. On success, restarts zero calibration;
  // on invalid input, returns false and leaves the sensor state unchanged.
  bool configureFilter(unsigned int windowSize, float leaveZeroKpa,
                       float returnToZeroKpa);

  // Restart pressure zeroing without reinitializing I2C. This returns
  // immediately; the next 10 successful reads establish the new zero.
  // Keep the sensor at ambient pressure during those reads.
  void zero();

  // Start one measurement, wait 50 ms, and read pressure and temperature.
  // On Ok, pressureKpa is the weighted, zero-adjusted pressure with a
  // hysteresis around zero (defaults: leave above +/-0.10 kPa, return within
  // +/-0.05 kPa). pressureRawKpa is the latest zero-adjusted sample.
  // Zeroing means more successful reads are needed; on any result other than
  // Ok, measurement is left unchanged.
  ReadResult read(Measurement &measurement);

private:
  static constexpr uint8_t ZERO_SAMPLE_COUNT = 10;

  // Read one byte using a register-address write followed by a separate read.
  bool readRegister(uint8_t reg, uint8_t &value);
  // Store one sample and calculate the linearly weighted moving average.
  float filteredPressure(float pressureKpa);

  float pressureReadings[MAX_PRESSURE_WINDOW_SIZE] = {};
  unsigned int pressureWindowSize = 10;
  uint8_t pressureNext = 0;
  uint8_t pressureCount = 0;
  uint8_t zeroSampleCount = 0;
  float zeroWeightedSum = 0.0f;
  float pressureZeroKpa = 0.0f;
  float sensorFullScaleKpa = 200.0f;
  float sensorTemperatureOffsetC = XDB401_TEMPERATURE_OFFSET_C;
  float leaveZeroThresholdKpa = 0.10f;
  float returnZeroThresholdKpa = 0.05f;
  bool pressureZeroSet = false;
  bool pressureIsZero = true;
};

#endif
