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

namespace {
constexpr uint8_t SENSOR_ADDR = 0x7F;
// Match this full scale to the sensor's pressure range: 0.2 MPa = 200 kPa.
constexpr float FULL_SCALE_KPA = 200.0f;
// A deadband suppresses small changes around zero, including real pressure.
constexpr float PRESSURE_ZERO_DEADBAND_KPA = 0.05f;
}

// Initialize the bus and discard any zero and filter history from earlier use.
bool XDB401::begin() {
  if (!Wire.begin(XDB401_SDA_PIN, XDB401_SCL_PIN, 100000)) return false;
  pressureNext = 0;
  pressureCount = 0;
  pressureZeroKpa = 0.0f;
  pressureZeroSet = false;
  return true;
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
  // Sign extension is done explicitly after assembly, before scaling.
  int32_t pressureRaw = (int32_t(data[0]) << 16) |
                        (int32_t(data[1]) << 8) | data[2];
  int32_t temperatureRaw = (int32_t(data[3]) << 8) | data[4];

  if (pressureRaw >= 0x800000) pressureRaw -= 0x1000000;
  if (temperatureRaw >= 0x8000) temperatureRaw -= 0x10000;

  // Pressure is scaled by the configured full scale; temperature uses
  // 1/256 C per count, plus the sensor-specific correction in XDB401.h.
  float pressureKpa = filteredPressure(pressureRaw * (FULL_SCALE_KPA / 8388608.0f));
  if (pressureCount < PRESSURE_WINDOW_SIZE) return ReadResult::Zeroing;
  // The first complete window defines ambient pressure as zero. The sensor
  // must be unpressurized during these initial successful readings.
  if (!pressureZeroSet) {
    pressureZeroKpa = pressureKpa;
    pressureZeroSet = true;
  }
  pressureKpa -= pressureZeroKpa;
  if (pressureKpa >= -PRESSURE_ZERO_DEADBAND_KPA &&
      pressureKpa <= PRESSURE_ZERO_DEADBAND_KPA) {
    pressureKpa = 0.0f;
  }
  measurement.pressureKpa = pressureKpa;
  measurement.temperatureC = temperatureRaw / 256.0f + XDB401_TEMPERATURE_OFFSET_C;
  return ReadResult::Ok;
}

// Use a circular buffer so no samples need to be shifted. The oldest sample
// has weight 1 and the newest has weight N, where N is the number of samples.
float XDB401::filteredPressure(float pressureKpa) {
  pressureReadings[pressureNext] = pressureKpa;
  pressureNext = (pressureNext + 1) % PRESSURE_WINDOW_SIZE;
  if (pressureCount < PRESSURE_WINDOW_SIZE) ++pressureCount;

  float weightedSum = 0.0f;
  for (uint8_t i = 0; i < pressureCount; ++i) {
    uint8_t index = (pressureNext + PRESSURE_WINDOW_SIZE - 1 - i) % PRESSURE_WINDOW_SIZE;
    weightedSum += pressureReadings[index] * (pressureCount - i);
  }
  return weightedSum / (pressureCount * (pressureCount + 1) / 2);
}

// Select a register, end that transaction, then request its byte. Check both
// transactions so callers can distinguish a failed read from valid zero data.
bool XDB401::readRegister(uint8_t reg, uint8_t &value) {
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(SENSOR_ADDR, uint8_t(1)) != 1) return false;
  value = Wire.read();
  return true;
}
