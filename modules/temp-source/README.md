# temp-source

temp-source picks one temperature out of several sensors. It is a module for [XeWe OS](https://github.com/xewe-labs/xewe-os), built on [XeWeCore](https://github.com/xewe-labs/xewe-os-core). Sensor modules such as [temp-sensor-web](../temp-sensor-web) and [temp-sensor-mlx90614](../temp-sensor-mlx90614) register with it in their constructors. Your code listens to the hub, and it receives the readings of one active source only. An offline sensor can never overwrite a good reading of another.

## How it works

- With `use` set to `auto`, the active source is the first online one in registration order. That is the order of the `declare` lines in `src/Modules.h`.
- A source that comes online later does not take over from an online active source, so the choice does not flap.
- When the active source goes offline, the next online source takes over and its reading is announced. When none is online, the listeners get one event with `NaN` and `online == false`.
- With `use` set to a source id, that source wins whenever it is online. While it is offline the hub falls back to the auto choice.
- Settings of the hub are not asked at first boot, and the hub cannot be disabled.

## For your code

```cpp
#include <XeWeModules.h>   // generated, includes TempSource/TempSource.h

struct Fan : TemperatureListener {
    void on_temperature(const TemperatureSource& source, float celsius, bool online) override {
        // online == false means celsius is NaN
    }
};
// Fan fan; temp_source.add_listener(&fan);   // up to XEWE_TEMP_SOURCE_LISTENERS_MAX
// temp_source.get_temp(), temp_source.is_online(), temp_source.active(), temp_source.get_json()
```

A new sensor module inherits `xewe::Module` and `TemperatureSource` (`TemperatureSource.h`), takes `TempSource&` in its constructor, adds `depends_modules=temp-source`, and calls `temp_source.add(*this)`. It must set its online state before it notifies its listeners and must pass `NaN` while offline.

## Commands

Commands start with `$temp`.

| Command | Description | Sample Usage |
| :--- | :--- | :--- |
| **`sources`** | List the registered sources, their readings and which one is active (`*`). | `$temp sources` |
| **`use`** | Choose `auto` or a source id. An unknown id is refused. | `$temp use mlx90614` |
| **`print_json`** | The active reading and every source as JSON. | `$temp print_json` |
| **`set`** / **`get`** / **`schema`** | Settings table: `use`. | `$temp get use` |

## Requirements

| | |
|---|---|
| Modules | none |
| Libraries | XeWeCore >=3.1.0,<4.0.0 |
| Boards | ESP32-C3, ESP32-C6, ESP32-S3 (arduino-esp32 3.x) |

Metadata is in [`module.properties`](module.properties).

## Settings and NVS keys

| Key (namespace `temp`) | Type | Default | Meaning |
|---|---|---|---|
| `use` | str ≤ 15 | `auto` | `auto`, or the id of a registered source (`mlx90614`, `temp_web`). An unknown id is put back to `auto` |

## Build defines (`src/TempSource/Config.h`)

All names start with `XEWE_TEMP_SOURCE_`. `./setup.sh` appends the file to the project's `Config.h` as a block of commented-out lines, following [XeWeCore's `doc/CONFIG.md`](https://github.com/xewe-labs/xewe-os-core/blob/main/doc/CONFIG.md).

| Name | Default | Meaning |
|---|---|---|
| `XEWE_TEMP_SOURCE_USE` | `"auto"` | default of the `use` row |
| `XEWE_TEMP_SOURCE_MAX_SOURCES` | `4` | sources that can register (fixed array) |
| `XEWE_TEMP_SOURCE_LISTENERS_MAX` | `4` | listener slots of the hub |

## Tests

`tests/board/test_temp-source.py` and `tests/unit/test_temp-source.py` run through an xewe-os harness (see the repo [README](../../README.md)):

```sh
build/tools/.venv/bin/python -m xewe test --module temp-source              # the manifest's chip
build/tools/.venv/bin/python -m xewe test --module temp-source --unit-only  # no build
```

- The unit tests build `tests/unit/test_select.cpp` with g++: selection, fallback, no flapping, the events that a listener sees, and the JSON helpers.
- `test_compiles` builds the firmware and runs without a board. `test_status`, `test_sources`, `test_use_and_undo`, `test_settings_table` and `test_print_json` need a provisioned board.
