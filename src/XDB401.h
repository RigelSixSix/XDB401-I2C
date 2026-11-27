#ifndef XDB401_H
#define XDB401_H

#include <stdint.h>

#ifndef XDB401_SDA_PIN
#define XDB401_SDA_PIN 8
#endif

#ifndef XDB401_SCL_PIN
#define XDB401_SCL_PIN 9
#endif

constexpr float XDB401_TEMPERATURE_OFFSET_C = 8.7f;

class XDB401 {
public:
  struct Measurement {
    float pressureKpa;
    float temperatureC;
  };

  enum class ReadResult {
    Ok,
    CommandNotAcknowledged,
    RegisterReadFailed
  };

  bool begin();
  ReadResult read(Measurement &measurement);

private:
  bool readRegister(uint8_t reg, uint8_t &value);
};

#endif
