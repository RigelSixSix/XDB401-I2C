# XDB401 I2C sensor library

An Arduino-framework ESP32 library for reading an XDB401 I2C pressure and
temperature sensor. The included PlatformIO example targets the Freenove
ESP32-S3 WROOM board.

Created by Don Gibson, Greybeard Precision Studio.

## Hardware and wiring

By default, the driver is configured for a 3.3 V, 0.2 MPa (200 kPa full-scale) sensor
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

The [example](examples/basic/basic.ino) uses the local library through
`symlink://.` in [platformio.ini](platformio.ini). To use the library in
another PlatformIO project, add this repository as a library dependency or
copy it into that project's `lib` directory, then include `XDB401.h`.
The driver uses the ESP32 Arduino `Wire.begin(sda, scl, frequency)` API and is
not claimed to work on other Arduino platforms.

For the Arduino IDE, install the ESP32 Arduino core and this library, then open
[basic.ino](examples/basic/basic.ino). The sketch contains the settings,
`setup()`, and `loop()`. PlatformIO builds the same sketch through
[firmware/main.cpp](firmware/main.cpp). The sketch compiles with ESP32 core
3.3.12 using ESP32S3 Dev Module, 8 MB flash, OPI PSRAM, hardware USB CDC/JTAG,
and USB CDC on boot enabled. The Arduino IDE GUI and an Arduino-built upload
have not yet been validated.

### Example output and re-zeroing

At 115200 baud, send `c` for readable Serial Monitor output or `p` for
Arduino Serial Plotter output. Commands are case-insensitive, and newline
characters are optional. Both formats show the latest raw (zero-adjusted)
and filtered pressures and temperature.

The example starts in console mode. To start in plotter mode instead, set
`XDB401_EXAMPLE_PLOTTER` to `1` in [basic.ino](examples/basic/basic.ino)
or use the build flag `-DXDB401_EXAMPLE_PLOTTER=1`, then rebuild and upload.
Plotter output uses named, comma-separated values. Temperature's larger scale
can make small pressure changes harder to see. To hide it in the plot, set
`XDB401_PLOT_TEMPERATURE` to `0` and rebuild. Startup,
calibration, and error messages are text and are best read in the Serial Monitor.

To re-zero, leave the sensor at ambient pressure and send `z` (or `Z`) from
the serial console or plotter. The example calls `zero()` and waits for 10
successful readings before printing data again. If your serial tools cannot
share the port, close one before opening the other.

## Reading the sensor

Call `begin()` once to initialize I2C. Call `read(measurement)` repeatedly and
check its `ReadResult` before using the measurement:

| Result | Meaning |
| --- | --- |
| `Ok` | Both pressure values in kPa and temperature in degrees Celsius are available. |
| `Zeroing` | Calibration needs more successful readings. |
| `CommandNotAcknowledged` | The sensor did not acknowledge the measurement command. |
| `RegisterReadFailed` | A data register could not be read. |

`read()` leaves the supplied measurement unchanged unless it returns `Ok`.
After a successful measurement command, each read waits at least 50 ms for
sensor conversion.

On `Ok`, `measurement.pressureKpa` is the filtered, zero-adjusted pressure
with a deadband. `measurement.pressureRawKpa` is the latest individual
pressure sample with the same zero adjustment, but no averaging or deadband;
it is not the sensor's unscaled register value. `measurement.temperatureC`
contains the temperature.

### Pressure zero and filtering

Keep the sensor at **ambient pressure** during the first 10 successful reads
after `begin()` or `zero()`. Their linearly weighted average becomes the zero
reference; failed reads do not count. `zero()` returns immediately and clears
the filter history without reinitializing I2C. Continue calling `read()` until
it returns `Ok`; measurements remain unchanged while it returns `Zeroing`.
Calling `begin()` again also resets the calibration.
If the sensor is pressurized during calibration, later pressure readings will
be offset by that pressure.

By default, the driver averages the latest 10 successful readings, weighting
newer samples more heavily. To change the window and zero thresholds for a
sensor, edit the three pressure filter constants in
[basic.ino](examples/basic/basic.ino), then rebuild and upload. The example
passes them to `configureFilter(windowSize, leaveZeroKpa, returnToZeroKpa)`.
The window may be 1 to 100 samples; thresholds must be finite, nonnegative,
and the return threshold must not exceed the leave threshold. Invalid settings
return `false` without changing the sensor state; the example reports an error
and stops. A successful configuration restarts calibration.

Calibration always uses 10 samples, independently of the averaging window.
The moving average includes calibration samples and uses the samples available
until the window fills. With a window other than 10, the first filtered reading
can differ from zero if pressure changes during calibration.

After subtracting the fixed zero, `pressureKpa` stays at zero until the
filtered pressure exceeds the leave threshold (default +/-0.10 kPa); once
nonzero, it returns to zero within the return threshold (default +/-0.05 kPa).
These thresholds also hide real small pressures; averaging adds response lag
and does not eliminate all noise or drift. A drifting zero can still exceed
the thresholds, so re-zero at ambient pressure when needed.

### Sensor full scale and temperature correction

The default pressure full scale is 200 kPa and the default temperature
correction is `8.7` C. The correction was measured for the original sensor,
not the entire XDB401 product line. To use different settings, call
`configureSensor(fullScaleKpa, temperatureOffsetC)` before `begin()`, or
edit `SENSOR_FULL_SCALE_KPA` and `SENSOR_TEMPERATURE_OFFSET_C` in
[basic.ino](examples/basic/basic.ino). Set the correction to `0.0f` to report
the uncorrected sensor temperature.

The full scale must be positive and small enough for weighted sums, and both
arguments must be finite. Invalid settings return `false` without changing
the sensor state; the example reports an error and stops. A successful
configuration restarts pressure zeroing. The settings are per instance.
Changing the full scale does not establish compatibility with untested sensor
variants, and a single temperature offset does not guarantee accuracy across
the entire temperature range.

## Tests

The host-side tests use mock I2C transactions and require a C++11 compiler:

```sh
mkdir -p .pio/tests
c++ -std=c++11 -Wall -Wextra -Werror -I test/native \
  src/XDB401.cpp test/native/test_xdb401.cpp -o .pio/tests/xdb401-test
.pio/tests/xdb401-test
c++ -std=c++11 -Wall -Wextra -Werror -I test/example -I src \
  test/example/test_example.cpp -o .pio/tests/example-monitor-test
.pio/tests/example-monitor-test
c++ -std=c++11 -Wall -Wextra -Werror -DXDB401_EXAMPLE_PLOTTER=1 \
  -I test/example -I src test/example/test_example.cpp -o .pio/tests/example-plotter-test
.pio/tests/example-plotter-test
c++ -std=c++11 -Wall -Wextra -Werror -DXDB401_EXAMPLE_PLOTTER=1 \
  -DXDB401_PLOT_TEMPERATURE=0 -I test/example -I src \
  test/example/test_example.cpp -o .pio/tests/example-plotter-pressure-test
.pio/tests/example-plotter-pressure-test
```

These tests do not replace checking the sensor, wiring, and calibration on
physical hardware. The GitHub Actions workflow also runs these tests, Arduino
Lint's Library Manager submission checks, and an ESP32-S3 example compile.

## License

The software and documentation are licensed under the
[MIT License](LICENSE). Retain the copyright and permission notice when
distributing copies or substantial portions.
