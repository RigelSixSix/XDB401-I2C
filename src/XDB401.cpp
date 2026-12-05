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
#include "XDB401.h"

#include <Arduino.h>
#include <Wire.h>
#include <cmath>
#include <limits>

namespace {
constexpr uint8_t SENSOR_ADDR = 0x7F;
}

bool XDB401::configureSensor(float fullScaleKpa, float temperatureOffsetC) {
  const float maxWeightSum =
      MAX_PRESSURE_WINDOW_SIZE * (MAX_PRESSURE_WINDOW_SIZE + 1) / 2;
  if (!std::isfinite(fullScaleKpa) || fullScaleKpa <= 0.0f ||
      fullScaleKpa > std::numeric_limits<float>::max() / (2 * maxWeightSum) ||
      !std::isfinite(temperatureOffsetC)) {
    return false;
  }
  sensorFullScaleKpa = fullScaleKpa;
  sensorTemperatureOffsetC = temperatureOffsetC;
  zero();
  return true;
}

bool XDB401::configureFilter(unsigned int windowSize, float leaveZeroKpa,
                             float returnToZeroKpa) {
  if (windowSize == 0 || windowSize > MAX_PRESSURE_WINDOW_SIZE ||
      !std::isfinite(leaveZeroKpa) || !std::isfinite(returnToZeroKpa) ||
      leaveZeroKpa < 0.0f || returnToZeroKpa < 0.0f ||
      returnToZeroKpa > leaveZeroKpa) {
    return false;
  }
  pressureWindowSize = windowSize;
  leaveZeroThresholdKpa = leaveZeroKpa;
  returnZeroThresholdKpa = returnToZeroKpa;
  zero();
  return true;
}

// Initialize the bus and discard any zero and filter history from earlier use.
bool XDB401::begin() {
  if (!Wire.begin(XDB401_SDA_PIN, XDB401_SCL_PIN, 100000)) return false;
  zero();
  return true;
}

// Discard the old reference and filter history; read() collects the new zero.
void XDB401::zero() {
  pressureNext = 0;
  pressureCount = 0;
  zeroSampleCount = 0;
  zeroWeightedSum = 0.0f;
  pressureZeroKpa = 0.0f;
  pressureZeroSet = false;
  pressureIsZero = true;
}

// Read one sensor conversion. Failed transactions do not enter the filter or
// change the caller's measurement, so the caller can retry safely.
XDB401::ReadResult XDB401::read(Measurement &measurement) {
  // Register 0x30 accepts 0x0A to start a pressure/temperature conversion.
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(0x30);
  Wire.write(0x0A);
  if (Wire.endTransmission() != 0) {
    return ReadResult::CommandNotAcknowledged;
  }

  delay(50); // Allow the sensor to finish converting before reading its data.

  // The result registers are ordered from most to least significant byte.
  uint8_t data[5];
  for (uint8_t i = 0; i < 5; ++i) {
    if (!readRegister(0x06 + i, data[i])) {
      return ReadResult::RegisterReadFailed;
    }
  }

  // Assemble the signed 24-bit pressure and signed 16-bit temperature values.
  // Sign extension is done explicitly after asssembly, before scaling.
  int32_t pressureRaw = (int32_t(data[0]) << 16) |
                        (int32_t(data[1]) << 8) | data[2];
  int32_t temperatureRaw = (int32_t(data[3]) << 8) | data[4];

  if (pressureRaw >= 0x800000) pressureRaw -= 0x1000000;
  if (temperatureRaw >= 0x8000) temperatureRaw -= 0x10000;

  // Pressure is scaled by the configured full scale; temperature uses
  // 1/256 C per count, plus the sensor-specific correction.
  const float sampleKpa = (pressureRaw / 8388608.0f) * sensorFullScaleKpa;
  float pressureKpa = filteredPressure(sampleKpa);
  if (!pressureZeroSet) {
    ++zeroSampleCount;
    zeroWeightedSum += sampleKpa * zeroSampleCount;
    if (zeroSampleCount < ZERO_SAMPLE_COUNT) return ReadResult::Zeroing;
    // Calibration always uses ten samples, regardless of filter window size.
    pressureZeroKpa = zeroWeightedSum / (ZERO_SAMPLE_COUNT * (ZERO_SAMPLE_COUNT + 1) / 2);
    pressureZeroSet = true;
  }
  pressureKpa -= pressureZeroKpa;
  const float zeroThreshold = pressureIsZero ? leaveZeroThresholdKpa
                                              : returnZeroThresholdKpa;
  pressureIsZero = pressureKpa >= -zeroThreshold && pressureKpa <= zeroThreshold;
  if (pressureIsZero) {
    pressureKpa = 0.0f;
  }
  measurement.pressureKpa = pressureKpa;
  measurement.pressureRawKpa = sampleKpa - pressureZeroKpa;
  measurement.temperatureC = temperatureRaw / 256.0f + sensorTemperatureOffsetC;
  return ReadResult::Ok;
}

// I use a circular buffer, so no samples need to be shifted. The oldest sample
// has weight 1 and the newest has weight N, where N is the number of samples.
float XDB401::filteredPressure(float pressureKpa) {
  pressureReadings[pressureNext] = pressureKpa;
  pressureNext = (pressureNext + 1) % pressureWindowSize;
  if (pressureCount < pressureWindowSize) ++pressureCount;

  float weightedSum = 0.0f;
  for (uint8_t i = 0; i < pressureCount; ++i) {
    uint8_t index = (pressureNext + pressureWindowSize - 1 - i) % pressureWindowSize;
    weightedSum += pressureReadings[index] * (pressureCount - i);
  }
  return weightedSum / (pressureCount * (pressureCount + 1) / 2);
}

// Now select a register, end that transaction, then request its byte. Check both
// transactions so callers can distinguish a failed read from valid zero data.
bool XDB401::readRegister(uint8_t reg, uint8_t &value) {
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(SENSOR_ADDR, uint8_t(1)) != 1) return false;
  value = Wire.read();
  return true;
}
