// SPDX-FileCopyrightText: 2025-2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-mlx90614/src/TempSensorMlx90614/TempSensorMlx90614.h
#pragma once

#include <cmath>
#include <string>

#include <XeWeCore.h>

#include "../TempSource/TempSource.h"
#include "Config.h"
#include "Convert.h"

// MLX90614 infrared thermometer on I2C. The object temperature is the reading; the ambient
// temperature is an extra. Registers with the TempSource hub. Owns Wire.
class TempSensorMlx90614 : public xewe::Module, public TemperatureSource {
public:
    TempSensorMlx90614(xewe::Os& host, TempSource& temp_source_ref);

    void begin_routines_required() override;
    void begin_routines_init() override;
    void begin_routines_common() override;
    void loop() override;
    void reset(const bool verbose = false, const bool do_restart = true,
        const bool keep_enabled = true) override;
    std::string status(const bool verbose = false) const override;
    xewe::Settings settings() const override;

    // TemperatureSource: the object temperature, NaN while disabled or offline, never an error
    // value such as 1037 C
    const char* source_id() const override;
    const char* source_name() const override;
    float get_temp() const override;
    bool is_online() const override;
    std::string detail() const override;
    std::string get_json() const override;
    bool add_listener(TemperatureListener* l) override {
        return listeners.add(l);
    }
    bool remove_listener(TemperatureListener* l) override {
        return listeners.remove(l);
    }

    float get_ambient_temp() const;
    uint32_t get_error_count() const {
        return read_errors;
    }
    bool set_i2c_address(uint8_t new_address);
    bool set_pins(uint8_t sda, uint8_t scl);

protected:
    // `addr`: re-poll; `sda`/`scl`: restart the bus on the new pins (claims follow)
    void on_setting_changed(const xewe::SettingDef& def) override;

private:
    bool pins_configured() const;
    bool pins_usable(uint8_t sda, uint8_t scl) const;
    void start_bus();
    float read_i2c_temp(uint8_t register_address);
    void poll();
    void notify();
    void release_pins();
    int scan();

    void read_cmd(xewe::span<const std::string> args);
    void scan_cmd(xewe::span<const std::string> args);
    void set_addr_cmd(xewe::span<const std::string> args);
    void set_pins_cmd(xewe::span<const std::string> args);

    TempSource& temp_source;
    xewe::ListenerSet<TemperatureListener, XEWE_TEMP_SENSOR_MLX90614_LISTENERS_MAX> listeners;

    float cached_object_temp{NAN};
    float cached_ambient_temp{NAN};
    bool sensor_online{false};
    bool bus_started{false};
    bool reported{false};        // a state has been announced to the listeners
    bool reported_online{false}; // the state that was announced last
    uint32_t last_read_time{0};
    uint32_t read_errors{0}; // error flag or short read (not a missing sensor)

    uint8_t sda_pin{255}; // table rows `sda`, `scl`, `addr`
    uint8_t scl_pin{255};
    uint8_t i2c_address{XEWE_TEMP_SENSOR_MLX90614_ADDR};
    uint8_t bus_sda{255}; // the pins claimed for the running bus
    uint8_t bus_scl{255};
    bool batch{false}; // set_pins: one bus restart

    static constexpr uint8_t MLX_RAM_TA = 0x06;
    static constexpr uint8_t MLX_RAM_TOBJ1 = 0x07;
    static constexpr uint8_t UNSET_PIN = 255;
};
