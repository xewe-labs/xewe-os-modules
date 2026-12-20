// SPDX-FileCopyrightText: 2025-2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-mlx90614/src/TempSensorMlx90614/TempSensorMlx90614.cpp

#include "TempSensorMlx90614.h"

#include <Wire.h>
#include <driver/gpio.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

TempSensorMlx90614::TempSensorMlx90614(xewe::Os& host, TempSource& temp_source_ref)
    : xewe::Module(host,
          /* id                  */ "mlx90614",
          /* name                */ "MLX90614",
          /* description         */ "Contactless I2C temperature sensor (object and ambient)",
          /* requires_init_setup */ true,
          /* can_be_disabled     */ true,
          /* has_cli_commands    */ true),
      temp_source(temp_source_ref) {
    add_requirement(temp_source);

    register_command({"read", "Read the sensor now", "$mlx90614 read", 0,
        [this](xewe::span<const std::string> args) { read_cmd(args); }});

    register_command({"scan", "Scan the I2C bus for devices (stops after 1.5 s or on a dead bus)",
        "$mlx90614 scan", 0, [this](xewe::span<const std::string> args) { scan_cmd(args); }});

    register_command(
        {"set_addr", "Set the sensor's I2C address (hex, 0x01-0x7F)", "$mlx90614 set_addr 0x5A", 1,
            [this](xewe::span<const std::string> args) { set_addr_cmd(args); }});

    register_command(
        {"set_pins", "Set the I2C pins and restart the bus: <sda> <scl>", "$mlx90614 set_pins 4 5",
            2, [this](xewe::span<const std::string> args) { set_pins_cmd(args); }});

    register_command({"print_json", "Print the sensor data as JSON", "$mlx90614 print_json", 0,
        [this](xewe::span<const std::string>) { os.serial.print(get_json()); }});

    temp_source.add(*this);
}

xewe::Settings TempSensorMlx90614::settings() const {
    // 255 = pin not configured
    static constexpr xewe::SettingDef table[] = {
        xewe::setting<&TempSensorMlx90614::i2c_address>("addr", 0x01, 0x7F,
            XEWE_TEMP_SENSOR_MLX90614_ADDR, "I2C address (decimal; set_addr takes hex)"),
        xewe::setting<&TempSensorMlx90614::sda_pin>(
            "sda", 0, 255, XEWE_TEMP_SENSOR_MLX90614_SDA, "I2C SDA GPIO, 255 = none"),
        xewe::setting<&TempSensorMlx90614::scl_pin>(
            "scl", 0, 255, XEWE_TEMP_SENSOR_MLX90614_SCL, "I2C SCL GPIO, 255 = none"),
    };
    return {table, this};
}

void TempSensorMlx90614::begin_routines_required() {
    // the core loaded addr/sda/scl (table default, then NVS) before this routine
    if (pins_configured()) {
        start_bus();
        poll();
    }
}

void TempSensorMlx90614::begin_routines_init() {
#if defined(XEWE_TEMP_SENSOR_MLX90614_SDA_PROMPT) || defined(XEWE_TEMP_SENSOR_MLX90614_SCL_PROMPT)
    if (pins_configured())
        return; // pins are stored or set by the build
    uint8_t sda = sda_pin;
    uint8_t scl = scl_pin;
    for (;;) {
#ifdef XEWE_TEMP_SENSOR_MLX90614_SDA_PROMPT
        sda = os.serial.get_uint8("MLX90614 I2C SDA GPIO (255 = no sensor)");
#endif
#ifdef XEWE_TEMP_SENSOR_MLX90614_SCL_PROMPT
        scl = os.serial.get_uint8("MLX90614 I2C SCL GPIO (255 = no sensor)");
#endif
        if (sda == UNSET_PIN && scl == UNSET_PIN)
            return; // no sensor: the module stays offline
        if (pins_usable(sda, scl))
            break;
        os.serial.print("! MLX90614: give two different free output GPIOs, or 255 for both");
    }
    batch = true; // both rows, then one bus restart
    apply_setting("sda", std::to_string(sda));
    apply_setting("scl", std::to_string(scl));
    batch = false;
    start_bus();
    poll();
#endif
}

void TempSensorMlx90614::begin_routines_common() {
    char buf[96];
    if (!pins_configured()) {
        os.serial.print("MLX90614: I2C pins not set; use $mlx90614 set_pins <sda> <scl>");
    } else if (sensor_online) {
        snprintf(buf, sizeof(buf), "MLX90614: online at 0x%02X, %.2f C", i2c_address,
            static_cast<double>(cached_object_temp));
        os.serial.print(buf);
    } else {
        snprintf(buf, sizeof(buf), "MLX90614: no sensor at 0x%02X (SDA %u, SCL %u)", i2c_address,
            sda_pin, scl_pin);
        os.serial.print(buf);
    }
    if (!reported)
        notify(); // no poll ran (pins not set or refused): announce offline once
}

void TempSensorMlx90614::loop() {
    if (!bus_started)
        return;
    const uint32_t interval = sensor_online ? XEWE_TEMP_SENSOR_MLX90614_POLL_MS
                                            : XEWE_TEMP_SENSOR_MLX90614_OFFLINE_POLL_MS;
    if (millis() - last_read_time < interval)
        return;
    poll();
}

void TempSensorMlx90614::reset(const bool verbose, const bool do_restart, const bool keep_enabled) {
    cached_object_temp = NAN;
    cached_ambient_temp = NAN;
    sensor_online = false;
    if (bus_started)
        Wire.end();
    bus_started = false;
    release_pins();
    notify();
    // wipes the "mlx90614" namespace and reloads the table defaults
    Module::reset(verbose, do_restart, keep_enabled);
}

std::string TempSensorMlx90614::status(const bool verbose) const {
    std::string s = Module::status(false);
    char buf[200];
    if (pins_configured()) {
        snprintf(buf, sizeof(buf), "\nPins: SDA %u, SCL %u\nAddress: 0x%02X\nOnline: %s", sda_pin,
            scl_pin, i2c_address, sensor_online ? "yes" : "no");
    } else {
        snprintf(
            buf, sizeof(buf), "\nPins: not configured\nAddress: 0x%02X\nOnline: no", i2c_address);
    }
    s += buf;
    if (sensor_online) {
        snprintf(buf, sizeof(buf), "\nObject: %.2f C\nAmbient: %.2f C",
            static_cast<double>(cached_object_temp), static_cast<double>(cached_ambient_temp));
    } else {
        snprintf(buf, sizeof(buf), "\nObject: n/a (offline)");
    }
    s += buf;
    s += "\nRead errors: " + std::to_string(read_errors);
    if (verbose)
        os.serial.print(s);
    return s;
}

// ---- API ----------------------------------------------------------------------------------------

const char* TempSensorMlx90614::source_id() const {
    return "mlx90614";
}

const char* TempSensorMlx90614::source_name() const {
    return "MLX90614";
}

float TempSensorMlx90614::get_temp() const {
    return (!is_disabled() && sensor_online) ? cached_object_temp : NAN;
}

float TempSensorMlx90614::get_ambient_temp() const {
    return (!is_disabled() && sensor_online) ? cached_ambient_temp : NAN;
}

bool TempSensorMlx90614::is_online() const {
    return !is_disabled() && sensor_online;
}

std::string TempSensorMlx90614::detail() const {
    if (!pins_configured())
        return "pins not set";
    char buf[48];
    snprintf(buf, sizeof(buf), "SDA %u, SCL %u, 0x%02X", sda_pin, scl_pin, i2c_address);
    return buf;
}

std::string TempSensorMlx90614::get_json() const {
    const bool on = is_online();
    const std::string extra =
        ",\"ambient_temp\":" + tempsrc::json_number(on ? cached_ambient_temp : NAN) +
        ",\"i2c_address\":" + std::to_string(i2c_address) +
        ",\"sda_pin\":" + std::to_string(sda_pin) + ",\"scl_pin\":" + std::to_string(scl_pin) +
        ",\"read_errors\":" + std::to_string(read_errors);
    return tempsrc::source_json(source_id(), source_name(), on, cached_object_temp, extra);
}

// Announces a reading, or the offline state once: an absent or unconfigured sensor does not repeat
// it on every poll.
void TempSensorMlx90614::notify() {
    if (!sensor_online && reported && !reported_online)
        return;
    reported = true;
    reported_online = sensor_online;
    const float obj = sensor_online ? cached_object_temp : NAN;
    const bool on = sensor_online;
    listeners.notify([&](TemperatureListener& l) { l.on_temperature(*this, obj, on); });
}

bool TempSensorMlx90614::set_i2c_address(uint8_t new_address) {
    if (is_disabled() || !mlx90614_fx::valid_address(new_address))
        return false;
    return apply_setting(
        "addr", std::to_string(new_address)); // saves, then on_setting_changed polls
}

bool TempSensorMlx90614::set_pins(uint8_t sda, uint8_t scl) {
    if (is_disabled() || !pins_usable(sda, scl))
        return false;
    batch = true; // both rows, then one bus restart
    apply_setting("sda", std::to_string(sda));
    apply_setting("scl", std::to_string(scl));
    batch = false;
    start_bus();
    poll();
    return true;
}

void TempSensorMlx90614::on_setting_changed(const xewe::SettingDef& def) {
    if (batch || is_disabled())
        return;
    const std::string_view name = def.key;
    if (name == "addr") {
        if (bus_started)
            poll();
    } else if (name == "sda" || name == "scl") {
        start_bus(); // releases the old pins, claims the new ones
        if (bus_started)
            poll();
        else if (pins_configured())
            os.serial.print("! MLX90614: bus not started (pins equal, or claimed elsewhere)");
    }
}

// ---- internals ----------------------------------------------------------------------------------

bool TempSensorMlx90614::pins_configured() const {
    return sda_pin != UNSET_PIN && scl_pin != UNSET_PIN;
}

// two different output-capable GPIOs that no other module holds
bool TempSensorMlx90614::pins_usable(uint8_t sda, uint8_t scl) const {
    if (sda == scl || !GPIO_IS_VALID_OUTPUT_GPIO(sda) || !GPIO_IS_VALID_OUTPUT_GPIO(scl))
        return false;
    const char* sda_owner = xewe::pins::owner_of(sda);
    const char* scl_owner = xewe::pins::owner_of(scl);
    return !((sda_owner && id != sda_owner) || (scl_owner && id != scl_owner));
}

void TempSensorMlx90614::release_pins() {
    xewe::pins::release(bus_sda, id.c_str());
    xewe::pins::release(bus_scl, id.c_str());
    bus_sda = bus_scl = UNSET_PIN;
}

void TempSensorMlx90614::start_bus() {
    if (bus_started)
        Wire.end();
    bus_started = false;
    release_pins();
    if (!pins_configured() || sda_pin == scl_pin)
        return;
    // the core pin registry refuses a pin another module holds
    if (!xewe::pins::claim(sda_pin, id.c_str()))
        return;
    if (!xewe::pins::claim(scl_pin, id.c_str())) {
        xewe::pins::release(sda_pin, id.c_str());
        return;
    }
    bus_sda = sda_pin;
    bus_scl = scl_pin;
    bus_started = Wire.begin(sda_pin, scl_pin);
    if (bus_started)
        Wire.setTimeOut(XEWE_TEMP_SENSOR_MLX90614_WIRE_TIMEOUT_MS);
}

void TempSensorMlx90614::poll() {
    last_read_time = millis();
    const float obj = read_i2c_temp(MLX_RAM_TOBJ1);
    const float amb = std::isnan(obj) ? NAN : read_i2c_temp(MLX_RAM_TA);
    sensor_online = !std::isnan(obj) && !std::isnan(amb);
    if (sensor_online) {
        cached_object_temp = obj;
        cached_ambient_temp = amb;
    }
    notify();
}

float TempSensorMlx90614::read_i2c_temp(uint8_t register_address) {
    if (!bus_started)
        return NAN;

    Wire.beginTransmission(i2c_address);
    Wire.write(register_address);
    if (Wire.endTransmission(false) != 0)
        return NAN;

    // all 3 bytes (LSB, MSB, PEC) or nothing: a short read leaves stale bytes for the next call
    if (Wire.requestFrom(i2c_address, static_cast<uint8_t>(3)) != 3 || Wire.available() < 3) {
        while (Wire.available())
            Wire.read();
        read_errors++;
        return NAN;
    }
    const uint8_t lsb = static_cast<uint8_t>(Wire.read());
    const uint8_t msb = static_cast<uint8_t>(Wire.read());
    Wire.read(); // PEC, not checked
    // bit 15 is the error flag: 0xFFFF on a glitched bus would read as 1037 C
    float celsius;
    if (!mlx90614_fx::raw_to_celsius(lsb, msb, celsius)) {
        read_errors++;
        return NAN;
    }
    return celsius;
}

int TempSensorMlx90614::scan() {
    // bounded, because a bare bus without pull-ups would block the console for tens of seconds
    const uint16_t saved_timeout = Wire.getTimeOut();
    Wire.setTimeOut(XEWE_TEMP_SENSOR_MLX90614_SCAN_PROBE_MS);
    const uint32_t start = millis();
    int found = 0;
    uint8_t streak = 0;
    uint8_t address = 1;
    const char* stopped = nullptr;
    std::string results;
    for (; address < 0x78; address++) {
        if (millis() - start > XEWE_TEMP_SENSOR_MLX90614_SCAN_BUDGET_MS) {
            stopped = "time budget spent";
            break;
        }
        Wire.beginTransmission(address);
        const uint8_t result = Wire.endTransmission();
        if (result == 0) {
            char buf[64];
            snprintf(buf, sizeof(buf), "  Found device at 0x%02X%s\n", address,
                (address == mlx90614_fx::DEFAULT_ADDR) ? " (default MLX90614)" : "");
            results += buf;
            found++;
        }
        streak = mlx90614_fx::scan_error_streak(streak, result);
        if (streak >= mlx90614_fx::MAX_BUS_ERRORS_IN_A_ROW) {
            stopped = "bus not responding";
            break;
        }
    }
    Wire.setTimeOut(saved_timeout);

    char tail[128];
    if (stopped) {
        snprintf(tail, sizeof(tail),
            "Scan stopped at 0x%02X after %lu ms (%s). Check wiring and pull-up resistors.",
            address, static_cast<unsigned long>(millis() - start), stopped);
        results += tail;
        if (found == 0)
            results = "No I2C devices found. " + results;
    } else if (found == 0) {
        results = "No I2C devices found. Check wiring and pull-up resistors.";
    } else {
        results += "Scan complete. Found " + std::to_string(found) + " device(s).";
    }
    os.serial.print(results);
    return found;
}

// ---- commands -----------------------------------------------------------------------------------

void TempSensorMlx90614::read_cmd(xewe::span<const std::string>) {
    if (is_disabled(true))
        return;
    if (!bus_started) {
        os.serial.print(
            "! MLX90614: cannot read, pins not configured; run $mlx90614 set_pins <sda> <scl>");
        return;
    }
    const uint32_t errors_before = read_errors;
    poll();
    if (!sensor_online) {
        if (read_errors != errors_before)
            os.serial.print("! MLX90614: failed to read the sensor: error reply (bad bus or "
                            "address?), reported as offline");
        else
            os.serial.print(
                "! MLX90614: failed to read the sensor; check the I2C wiring or address");
        return;
    }
    char buf[80];
    snprintf(buf, sizeof(buf), "MLX90614: object %.2f C, ambient %.2f C",
        static_cast<double>(cached_object_temp), static_cast<double>(cached_ambient_temp));
    os.serial.print(buf);
}

void TempSensorMlx90614::scan_cmd(xewe::span<const std::string>) {
    if (is_disabled(true))
        return;
    if (!bus_started) {
        os.serial.print(
            "! MLX90614: cannot scan, pins not configured; run $mlx90614 set_pins <sda> <scl>");
        return;
    }
    os.serial.print("MLX90614: scanning the I2C bus...");
    scan();
}

void TempSensorMlx90614::set_addr_cmd(xewe::span<const std::string> args) {
    if (is_disabled(true))
        return;
    // hex with or without 0x; the whole token must parse
    uint8_t v = 0;
    if (mlx90614_fx::parse_address(args[0], v) && set_i2c_address(v)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "MLX90614: address set to 0x%02X and saved",
            static_cast<unsigned>(v));
        os.serial.print(buf);
    } else {
        os.serial.print("! MLX90614: invalid I2C address, use hex 0x01-0x7F (e.g. 0x5A)");
    }
}

void TempSensorMlx90614::set_pins_cmd(xewe::span<const std::string> args) {
    if (is_disabled(true))
        return;
    uint8_t sda, scl;
    if (!xewe::str::parse_int(args[0], sda) || !xewe::str::parse_int(args[1], scl) ||
        !set_pins(sda, scl)) {
        os.serial.print("! MLX90614: invalid pins, expected $mlx90614 set_pins <sda> <scl> (two "
                        "different output-capable GPIOs)");
        return;
    }
    os.serial.printf("MLX90614: pins set to SDA=%u SCL=%u, %s", sda_pin, scl_pin,
        sensor_online ? "sensor online" : "no valid data from the sensor");
}
