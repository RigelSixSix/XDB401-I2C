# XDB401 I2C sensor library

An Arduino-framework ESP32 library for reading an XDB401 I2C pressure and
temperature sensor. The included PlatformIO example targets the Freenove
ESP32-S3 WROOM board.

Created by Don Gibson, Greybeard Precision Studio.

## Hardware and wiring

The driver is configured for a 3.3 V, 0.2 MPa (200 kPa full-scale) sensor
using I2C address `0x7F`. Connect sensor power and ground according to its
documentation, SDA to GPIO 8, and SCL to GPIO 9. Use suitable pull-up
resistors to 3.3 V on SDA and SCL if the hardware does not already provide
them; do not connect ESP32 GPIO to a 5 V I2C bus.

Address `0x7F` is reserved by the I2C specification; compatibility depends on
the controller and sensor. This project has been tested with the named ESP32-S3
board and sensor, not with every XDB401 variant or controller.

Pin defaults are in [XDB401.h](src/XDB401.h). To override them without editing
the header, define `XDB401_SDA_PIN` and `XDB401_SCL_PIN` as **build-wide**
compiler flags, so they apply when the library itself is compiled. Defining
them only in an application source file is not sufficient.

## Build and run the example

Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
or the PlatformIO IDE extension. From the repository root:

```sh
platformio run
platformio run --target upload
platformio device monitor --baud 115200
```

PlatformIO normally detects the serial port automatically. If it selects the
wrong port, specify `--upload-port PORT` for upload and `--port PORT` for the
monitor. Close any other serial monitor before uploading. The example uses
native USB serial on the configured ESP32-S3 board.

The [example](examples/basic/main.cpp) uses the local library through
`symlink://.` in [platformio.ini](platformio.ini). To use the library in
another PlatformIO project, add this repository as a library dependency or
copy it into that project's `lib` directory, then include `XDB401.h`.
The driver uses the ESP32 Arduino `Wire.begin(sda, scl, frequency)` API and is
not claimed to work on other Arduino platforms.

## Reading the sensor

Call `begin()` once to initialize I2C. Call `read(measurement)` repeatedly and
check its `ReadResult` before using the measurement:

| Result | Meaning |
| --- | --- |
| `Ok` | Pressure in kPa and temperature in degrees Celsius are available. |
| `Zeroing` | Initial calibration needs more successful readings. |
| `CommandNotAcknowledged` | The sensor did not acknowledge the measurement command. |
| `RegisterReadFailed` | A data register could not be read. |

`read()` leaves the supplied measurement unchanged unless it returns `Ok`.
Each read blocks for at least 50 ms for sensor conversion.

### Pressure zero and filtering

Keep the sensor at **ambient pressure** during the first 10 successful reads
after `begin()`. Their linearly weighted average becomes the zero reference;
failed reads do not count. Calling `begin()` again resets the calibration.
If the sensor is pressurized during calibration, later pressure readings will
be offset by that pressure.

After zeroing, the driver reports a moving average of the latest 10 successful
readings, assigning weights 1 through 10 from oldest to newest. The fixed
zero is subtracted, and values within +/-0.05 kPa of zero are reported as
0.00 kPa. This deadband also hides real pressures in that range; averaging
adds response lag and does not eliminate all noise or drift. The full-scale
and deadband constants are in [XDB401.cpp](src/XDB401.cpp).

### Temperature correction

The default `XDB401_TEMPERATURE_OFFSET_C` in [XDB401.h](src/XDB401.h) is
`8.7` C, a correction for the original sensor, not a universal calibration.
Measure and adjust it for your sensor; set it to `0.0f` to report the
uncorrected sensor temperature. A single offset does not guarantee accuracy
across the entire temperature range.

## Tests

The host-side tests use mock I2C transactions and require a C++11 compiler:

```sh
mkdir -p .pio/tests
c++ -std=c++11 -Wall -Wextra -Werror -I test/native \
  src/XDB401.cpp test/native/test_xdb401.cpp -o .pio/tests/xdb401-test
.pio/tests/xdb401-test
```

These tests do not replace checking the sensor, wiring, and calibration on
physical hardware.

## Attribution and licences

The software is licensed under the [MIT License](https://opensource.org/license/mit).
Please retain the author attribution, copyright notice, and MIT permission
notice when distributing copies or substantial portions of the software.

The documentation is licensed under
[Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).
Credit Don Gibson, Greybeard Precision Studio, link to the licence, and
indicate changes when sharing or adapting it. See [LICENSE](LICENSE).
