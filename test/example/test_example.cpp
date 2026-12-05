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
#include <cassert>
#include <cstdarg>
#include <cstdio>

#ifndef XDB401_PLOT_TEMPERATURE
#define TEST_DEFAULT_PLOT_TEMPERATURE
#endif

#include "../../examples/basic/basic.ino"

TestSerial Serial;
static XDB401::ReadResult nextResult = XDB401::ReadResult::Zeroing;
static unsigned zeroCalls = 0;
static bool filterConfigured = false;
static bool sensorConfigured = false;

// Use the host formatter to check the exact serial data lines.
void TestSerial::printf(const char *format, ...) {
  char buffer[256];
  va_list args;
  va_start(args, format);
  const int length = std::vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  assert(length >= 0 && static_cast<unsigned>(length) < sizeof(buffer));
  output += buffer;
}

bool XDB401::begin() { return true; }
bool XDB401::configureSensor(float fullScaleKpa, float temperatureOffsetC) {
  sensorConfigured = fullScaleKpa == SENSOR_FULL_SCALE_KPA &&
                     temperatureOffsetC == SENSOR_TEMPERATURE_OFFSET_C;
  return sensorConfigured;
}
bool XDB401::configureFilter(unsigned int windowSize, float leaveZeroKpa,
                             float returnToZeroKpa) {
  filterConfigured = windowSize == PRESSURE_AVERAGE_SAMPLES &&
                     leaveZeroKpa == PRESSURE_LEAVE_ZERO_KPA &&
                     returnToZeroKpa == PRESSURE_RETURN_TO_ZERO_KPA;
  return filterConfigured;
}
void XDB401::zero() {
  ++zeroCalls;
  nextResult = ReadResult::Zeroing;
}
XDB401::ReadResult XDB401::read(Measurement &measurement) {
  if (nextResult == ReadResult::Ok) {
    measurement.pressureRawKpa = 0.123f;
    measurement.pressureKpa = 0.1f;
    measurement.temperatureC = 24.5f;
  }
  return nextResult;
}

int main() {
  setup();
  assert(sensorConfigured && filterConfigured);
  Serial.output.clear();
  loop();
  assert(Serial.output.empty()); // No measurement is ready during zeroing.

  nextResult = XDB401::ReadResult::Ok;
  loop();
#if XDB401_PLOT_TEMPERATURE
  const char *plotterData = "Raw_kPa:0.123,Filtered_kPa:0.100,Temperature_C:24.50\n";
#else
  const char *plotterData = "Raw_kPa:0.123,Filtered_kPa:0.100\n";
#endif
#ifdef TEST_DEFAULT_PLOT_TEMPERATURE
  assert(std::string(plotterData) ==
         "Raw_kPa:0.123,Filtered_kPa:0.100,Temperature_C:24.50\n");
#endif
  const char *consoleData = "Raw: 0.12 kPa  Filtered: 0.1 kPa  Temperature: 24.50 C\n";
#if XDB401_EXAMPLE_PLOTTER
  const char *initialData = plotterData;
#else
  const char *initialData = consoleData;
#endif
  assert(Serial.output == std::string("Pressure zero set\n") + initialData);

  // Switching formats does not restart zeroing, and both cases are accepted.
  Serial.output.clear();
  Serial.input = "p\r\n";
  loop();
  assert(zeroCalls == 0);
  assert(Serial.output == std::string("Arduino serial plotter output selected\n") + plotterData);
  Serial.output.clear();
  Serial.input = "C\n";
  loop();
  assert(Serial.output == std::string("Console output selected\n") + consoleData);
  Serial.output.clear();
  Serial.input = "P";
  loop();
  assert(Serial.output == std::string("Arduino serial plotter output selected\n") + plotterData);
  Serial.output.clear();
  Serial.input = "c";
  loop();
  assert(Serial.output == std::string("Console output selected\n") + consoleData);

  // Uppercase commands and terminal line endings must initiate exactly one
  // calibration; no stale measurement is printed while it is in progress.
  Serial.output.clear();
  Serial.input = "Z\r\n";
  loop();
  assert(zeroCalls == 1);
  assert(Serial.output == "Zeroing pressure: keep sensor at ambient pressure\n");
  Serial.output.clear();
  nextResult = XDB401::ReadResult::Ok;
  loop();
  assert(Serial.output == std::string("Pressure zero set\n") + consoleData);

  // Unknown commands and sensor errors remain visible in either output mode.
  Serial.output.clear();
  Serial.input = "x\n";
  nextResult = XDB401::ReadResult::RegisterReadFailed;
  loop();
  assert(Serial.output == "Unknown command; send c, p, or z\n"
                          "Sensor register read failed\n");

  Serial.output.clear();
  Serial.input = "z";
  loop();
  assert(zeroCalls == 2);
}
