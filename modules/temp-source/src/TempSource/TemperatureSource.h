// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/src/TempSource/TemperatureSource.h
// Standard headers only: tests/unit/test_select.cpp builds this file with the host g++.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>

class TemperatureSource;

// Called from the main loop after a reading or a change of state, so keep it short. Offline means
// celsius is NaN and online is false.
struct TemperatureListener {
    virtual ~TemperatureListener() = default;
    virtual void on_temperature(const TemperatureSource& source, float celsius, bool online) = 0;
};

// What a temperature sensor module offers besides being a xewe::Module. A sensor registers itself
// with the TempSource hub in its constructor.
class TemperatureSource {
public:
    virtual ~TemperatureSource() = default;

    virtual const char* source_id() const = 0;   // the module id, e.g. "mlx90614"
    virtual const char* source_name() const = 0; // the module name, e.g. "MLX90614"
    virtual float get_temp() const = 0;          // C; NaN while offline or disabled
    virtual bool is_online() const = 0;
    virtual std::string detail() const = 0;   // one short line: where the reading comes from
    virtual std::string get_json() const = 0; // one JSON object, see tempsrc::source_json
    virtual bool add_listener(TemperatureListener* listener) = 0;
    virtual bool remove_listener(TemperatureListener* listener) = 0;
};

namespace tempsrc {

// a JSON number with two decimals, or null for NaN and infinity
inline std::string json_number(float value) {
    if (!std::isfinite(value))
        return "null";
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", static_cast<double>(value));
    return buf;
}

inline std::string json_escape(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
            out += buf;
        } else {
            out += c;
        }
    }
    return out;
}

// {"source":"<id>","name":"<name>","online":b,"temp":n|null<extra>}; extra is a string of further
// members that starts with a comma, or empty
inline std::string source_json(const char* id, const char* name, bool online, float celsius,
    const std::string& extra = std::string()) {
    std::string out = "{\"source\":\"" + json_escape(id) + "\",\"name\":\"" + json_escape(name) +
        "\",\"online\":" + (online ? "true" : "false") +
        ",\"temp\":" + json_number(online ? celsius : NAN);
    out += extra;
    out += '}';
    return out;
}

} // namespace tempsrc
