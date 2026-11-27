#include "XDB401.h"

#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t SENSOR_ADDR = 0x7F;
constexpr float FULL_SCALE_KPA = 200.0f;
}

bool XDB401::begin() {
  return Wire.begin(XDB401_SDA_PIN, XDB401_SCL_PIN, 100000);
}

XDB401::ReadResult XDB401::read(Measurement &measurement) {
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(0x30);
  Wire.write(0x0A);
  if (Wire.endTransmission() != 0) {
    return ReadResult::CommandNotAcknowledged;
  }

  delay(50);

  uint8_t data[5];
  for (uint8_t i = 0; i < 5; ++i) {
    if (!readRegister(0x06 + i, data[i])) {
      return ReadResult::RegisterReadFailed;
    }
  }

  int32_t pressureRaw = (int32_t(data[0]) << 16) |
                        (int32_t(data[1]) << 8) | data[2];
  int32_t temperatureRaw = (int32_t(data[3]) << 8) | data[4];

  if (pressureRaw >= 0x800000) pressureRaw -= 0x1000000;
  if (temperatureRaw >= 0x8000) temperatureRaw -= 0x10000;

  measurement.pressureKpa = pressureRaw * (FULL_SCALE_KPA / 8388608.0f);
  measurement.temperatureC = temperatureRaw / 256.0f + XDB401_TEMPERATURE_OFFSET_C;
  return ReadResult::Ok;
}

bool XDB401::readRegister(uint8_t reg, uint8_t &value) {
  Wire.beginTransmission(SENSOR_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(SENSOR_ADDR, uint8_t(1)) != 1) return false;
  value = Wire.read();
  return true;
}
