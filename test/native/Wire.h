/*
 * XDB401 Sensor Library - Host Test
 * Created by Don Gibson, Greybeard Precision Studio
 * Copyright (c) 2026 Don Gibson, Greybeard Precision Studio
 * SPDX-License-Identifier: MIT
 *
 * You're welcome to use, modify, and share this code.
 * When distributing this code or substantial portions of it,
 * including modified versions or code incorporated into another
 * project, please retain this attribution and the licence notice.
 */
#pragma once

#include <stdint.h>

// Minimal I2C double: the test supplies register bytes and injects failures.
class TestWire {
public:
  uint8_t bytes[5] = {};
  uint8_t reg = 0;
  uint8_t writeCount = 0;
  bool failBegin = false;
  bool failCommand = false;
  bool failRegister = false;

  bool begin(int, int, int) { return !failBegin; }
  void beginTransmission(uint8_t) { writeCount = 0; }
  void write(uint8_t value) {
    if (writeCount++ == 0) reg = value;
  }
  uint8_t endTransmission() {
    return (writeCount == 2 ? failCommand : failRegister) ? 1 : 0;
  }
  uint8_t requestFrom(uint8_t, uint8_t) { return failRegister ? 0 : 1; }
  int read() { return bytes[reg - 0x06]; }
};

extern TestWire Wire;
