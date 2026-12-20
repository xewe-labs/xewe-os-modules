# temp-sensor-mlx90614

An MLX90614 infrared thermometer on I2C. A module for [XeWe OS](https://github.com/xewe-labs/xewe-os), built on [XeWeCore](https://github.com/xewe-labs/xewe-os-core). It reads the object temperature every 500 ms while the sensor answers, and every 5 s while it does not, and reports it to the [temp-source](../temp-source) hub. The ambient temperature is an extra. On first boot it asks for the SDA and SCL pins, and 255 means no sensor.

## How it works

- The default pins are 255, which means unset. The module then does nothing on the bus and reports offline once. A product sets its own pins with `XEWE_TEMP_SENSOR_MLX90614_SDA` and `_SCL` in its `Config.h`, which also skips the first-boot question.
- The sensor registers with the hub as source `mlx90614`. Other code listens to the hub. A listener of the sensor itself gets a reading after each poll and one offline event when the sensor goes away, not one per poll.
- An error reply is not a temperature. A short read is drained, and a word with the sensor's error flag (bit 15, where `0xFFFF` from a glitched bus would read as 1037.5 C) counts as a failed read. The sensor is then offline: `NaN`, JSON `null`, and `Read errors: N` in `status`.
- Wire has a timeout of 50 ms for every read.
- `scan` is bounded: 10 ms per probe, 1.5 s in total, and it stops after 3 bus errors in a row.
- SDA and SCL are claimed in the core pin registry while the bus runs, and a pin that another module holds is refused. This module owns `Wire`, so another module that calls `Wire.begin` on other pins would move the bus.
- The value mapping is in `Convert.h`, pure C++ that g++ tests on the host.

## Commands

Commands start with `$mlx90614`.

| Command | Description | Sample Usage |
| :--- | :--- | :--- |
| **`read`** | Read the sensor now. | `$mlx90614 read` |
| **`scan`** | Scan the I2C bus (bounded). | `$mlx90614 scan` |
| **`set_addr`** | Set the sensor address (hex, 0x01-0x7F); stored. | `$mlx90614 set_addr 0x5A` |
| **`set_pins`** | Set SDA and SCL (two different free output GPIOs) and restart the bus; stored. | `$mlx90614 set_pins 4 5` |
| **`print_json`** | `source`, `name`, `online`, `temp`, `ambient_temp`, `i2c_address`, `sda_pin`, `scl_pin`, `read_errors`. Temperatures are `null` while offline. | `$mlx90614 print_json` |
| **`set`** / **`get`** / **`schema`** | Settings table: `addr` (decimal), `sda`, `scl`. Setting a pin restarts the bus. | `$mlx90614 set addr 91` |

## For your code

```cpp
#include <XeWeModules.h>   // generated, includes TempSensorMlx90614/TempSensorMlx90614.h

temp_sensor_mlx90614.get_temp();          // object temperature in C, NaN while offline or disabled
temp_sensor_mlx90614.get_ambient_temp();  // NaN while offline or disabled
temp_sensor_mlx90614.is_online();
temp_sensor_mlx90614.set_i2c_address(0x5A);
temp_sensor_mlx90614.set_pins(4, 5);
```

## Requirements

| | |
|---|---|
| Modules | [temp-source](../temp-source) |
| Libraries | XeWeCore >=3.1.0,<4.0.0 (Wire comes with the esp32 core) |
| Boards | ESP32-C3, ESP32-C6, ESP32-S3 (arduino-esp32 3.x) |

Metadata is in [`module.properties`](module.properties).

## Settings and NVS keys

| Key (namespace `mlx90614`) | Type | Default | Meaning |
|---|---|---|---|
| `addr` | u8, 1 to 127 | `0x5A` | sensor I2C address (decimal in `set`, hex in `set_addr`) |
| `sda` | u8 | `255` | SDA GPIO, 255 = none; asked at first boot |
| `scl` | u8 | `255` | SCL GPIO, 255 = none; asked at first boot |

The keys are the ones that the project-local module of xewe-chill-os stored, so a pad keeps its address and pins. A board that has stored pins is not asked again.

## Build defines (`src/TempSensorMlx90614/Config.h`)

All names start with `XEWE_TEMP_SENSOR_MLX90614_`. `./setup.sh` appends the file to the project's `Config.h` as a block of commented-out lines, following [XeWeCore's `doc/CONFIG.md`](https://github.com/xewe-labs/xewe-os-core/blob/main/doc/CONFIG.md). `_ADDR`, `_SDA` and `_SCL` are the defaults of the three rows. `_SDA` and `_SCL` are asked at first boot, and uncommenting them pre-answers the question.

| Constant | Default | Meaning |
|---|---|---|
| `XEWE_TEMP_SENSOR_MLX90614_LISTENERS_MAX` | `2` | listener slots of the sensor |
| `XEWE_TEMP_SENSOR_MLX90614_POLL_MS` / `_OFFLINE_POLL_MS` | `500` / `5000` | poll period while online and offline, ms |
| `XEWE_TEMP_SENSOR_MLX90614_WIRE_TIMEOUT_MS` | `50` | Wire timeout of a read, ms |
| `XEWE_TEMP_SENSOR_MLX90614_SCAN_BUDGET_MS` / `_SCAN_PROBE_MS` | `1500` / `10` | `scan` time budget and per-probe timeout, ms |

On the C6, GPIO 4 and 5 are MTMS and MTDI. They work with I2C pull-ups unless a JTAG-select eFuse is burnt.

## Known issues

- The PEC byte is read and not checked. The error flag and the 3-byte rule catch the bus glitches seen so far.
- `scan` blocks the console for up to 1.5 s.

## Tests

`tests/board/test_temp-sensor-mlx90614.py` and `tests/unit/test_temp-sensor-mlx90614.py` run through an xewe-os harness (see the repo [README](../../README.md)):

```sh
build/tools/.venv/bin/python -m xewe test --module temp-sensor-mlx90614              # the manifest's chip
build/tools/.venv/bin/python -m xewe test --module temp-sensor-mlx90614 --unit-only  # no build
```

- The unit tests build `tests/unit/test_convert.cpp` with g++: raw value to C with the error flag, address checks and the scan error streak.
- `test_compiles` builds the firmware and runs without a board. The other board tests need a provisioned board and work without a sensor.
- `test_scan_bare_bus_is_bounded` needs `XEWE_TEST_MLX90614_SDA` and `XEWE_TEST_MLX90614_SCL` (free GPIOs, nothing attached). `test_read_temperature` needs a sensor and `XEWE_TEST_MLX90614_PRESENT=1`.
