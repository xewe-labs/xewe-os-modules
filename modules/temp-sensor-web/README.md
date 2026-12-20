# temp-sensor-web

temp-sensor-web reads a temperature from an HTTP URL. It is a module for [XeWe OS](https://github.com/xewe-labs/xewe-os), built on [XeWeCore](https://github.com/xewe-labs/xewe-os-core). It polls a `http://` URL that answers with one number in degrees Celsius, averages the readings of the last 10 s and reports the mean to the [temp-source](../temp-source) hub. A reading older than 30 s counts as offline. On first boot it asks for the URL, and an empty answer leaves the module off.

## How it works

- The request runs in its own FreeRTOS task (stack 6144 bytes), so a slow or dead host never blocks `loop()`. `loop()` only raises a flag every `period_ms` and picks up the result.
- The body is read through a bounded sink of 64 bytes. Three things count as an error: a longer body, a status other than 200, and text that is not one number from -40 to 200. An error is never reported as a reading.
- The module needs [wifi](../wifi) and sends no request while WiFi is down. Only `http://` works, because HTTPS is not supported.
- A body such as `47.5\n` is accepted. JSON such as `{"temp":47}` is not.
- The sensor registers with the hub as source `temp_web`. Other code listens to the hub, and reads `get_temp()` and `is_online()` there.

## Commands

Commands start with `$temp_web`.

| Command | Description | Sample Usage |
| :--- | :--- | :--- |
| **`url`** | Set the URL, or `none` to switch the module off. | `$temp_web url http://10.0.0.5:8088/temp` |
| **`read`** | Poll the URL now. The result shows in `status`. | `$temp_web read` |
| **`print_json`** | The reading as JSON (`source`, `name`, `online`, `temp`, `url`, `last_http`, `errors`). | `$temp_web print_json` |
| **`set`** / **`get`** / **`schema`** | Settings table: `url`, `period_ms`, `avg_ms`, `stale_ms`. | `$temp_web set avg_ms 5000` |

## Requirements

| | |
|---|---|
| Modules | [wifi](../wifi), [temp-source](../temp-source) |
| Libraries | XeWeCore >=3.1.0,<4.0.0 (the HTTP client comes with the esp32 core) |
| Boards | ESP32-C3, ESP32-C6, ESP32-S3 (arduino-esp32 3.x) |

Metadata is in [`module.properties`](module.properties).

## Settings and NVS keys

| Key (namespace `temp_web`) | Type | Default | Meaning |
|---|---|---|---|
| `url` | str ≤ 127 | `""` | `http://` URL that answers with one number in C; `""` = off. A value that is not an `http://` URL is put back |
| `period_ms` | u32, 1000 to 600000 | `1000` | poll period |
| `avg_ms` | u32, 0 to 60000 | `10000` | the reported value is the mean of the readings of this long; 0 = the latest reading |
| `stale_ms` | u32, 2000 to 3600000 | `30000` | no good reading for this long counts as offline |

The old `temp_lan` namespace of xewe-chill-os is not read. Set the URL again after the move.

## Build defines (`src/TempSensorWeb/Config.h`)

All names start with `XEWE_TEMP_SENSOR_WEB_`. `./setup.sh` appends the file to the project's `Config.h` as a block of commented-out lines, following [XeWeCore's `doc/CONFIG.md`](https://github.com/xewe-labs/xewe-os-core/blob/main/doc/CONFIG.md). The four settings have a define of their key name (`XEWE_TEMP_SENSOR_WEB_URL`, `_PERIOD_MS`, `_AVG_MS`, `_STALE_MS`). `XEWE_TEMP_SENSOR_WEB_URL` is asked at first boot: uncommenting it pre-answers the question, and a stored URL is never asked again.

| Constant | Default | Meaning |
|---|---|---|
| `XEWE_TEMP_SENSOR_WEB_TIMEOUT_MS` | `2000` | HTTP connect and read timeout |
| `XEWE_TEMP_SENSOR_WEB_MAX_BODY` | `64` | largest body read, bytes |
| `XEWE_TEMP_SENSOR_WEB_LISTENERS_MAX` | `2` | listener slots of the sensor |
| `XEWE_TEMP_SENSOR_WEB_TASK_STACK` | `6144` | stack of the fetch task, bytes |

## Tests

`tests/board/test_temp-sensor-web.py` and `tests/unit/test_temp-sensor-web.py` run through an xewe-os harness (see the repo [README](../../README.md)):

```sh
build/tools/.venv/bin/python -m xewe test --module temp-sensor-web              # the manifest's chip
build/tools/.venv/bin/python -m xewe test --module temp-sensor-web --unit-only  # no build
```

- The unit tests build `tests/unit/test_parse_body.cpp` with g++: the body parser, the URL check and the window average.
- `test_compiles` builds the firmware and runs without a board. The other board tests need a provisioned board.
- `test_reads_a_url` also needs `XEWE_TEST_TEMP_WEB_URL`, a URL that answers with one number (for example `python3 -m http.server` serving a file that holds `47.5`), and optionally `XEWE_TEST_TEMP_WEB_VALUE`. Without it the test skips.
