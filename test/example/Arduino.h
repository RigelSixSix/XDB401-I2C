/*
 * XDB401 Sensor Library - Example Test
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

#include <string>

// Capture serial messages and provide commands without a physical board.
class TestSerial {
public:
  std::string input;
  std::string output;

  void begin(int) {}
  int available() const { return static_cast<int>(input.size()); }
  int read() {
    if (input.empty()) return -1;
    const unsigned char value = input[0];
    input.erase(0, 1);
    return value;
  }
  void println(const char *text) { output += std::string(text) + '\n'; }
  void printf(const char *format, ...);
};

extern TestSerial Serial;
inline void delay(unsigned long) {}
