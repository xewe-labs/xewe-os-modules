// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-web/src/TempSensorWeb/ParseBody.h
// No Arduino or XeWeCore here: tests/unit/test_parse_body.cpp builds this file with the host g++.
#pragma once

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace temp_web_parse {

constexpr float MIN_TEMP = -40.0f;
constexpr float MAX_TEMP = 200.0f;

// A body of one number, surrounding whitespace allowed ("47.5\n"). NaN on anything else.
inline float parse_body(const std::string& body) {
    size_t a = 0, b = body.size();
    while (a < b && std::isspace(static_cast<unsigned char>(body[a])))
        ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(body[b - 1])))
        --b;
    if (a == b || b - a > 32)
        return NAN;
    const std::string s = body.substr(a, b - a);
    char* end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0' || !std::isfinite(v) || v < MIN_TEMP || v > MAX_TEMP)
        return NAN;
    return v;
}

// "" (off) or an http:// URL without spaces or control characters. HTTPS is not supported.
inline bool valid_url(const std::string& url) {
    if (url.empty())
        return true;
    if (url.size() <= 7 || url.compare(0, 7, "http://") != 0)
        return false;
    for (const char c : url)
        if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7F)
            return false;
    return true;
}

// Mean of the readings from the last `window_ms`, in a fixed ring (no heap).
class WindowAverage {
public:
    static constexpr size_t CAPACITY = 64;

    void add(uint32_t now_ms, float value) {
        if (count == CAPACITY)
            drop_oldest();
        const size_t i = (head + count) % CAPACITY;
        at_ms[i] = now_ms;
        values[i] = value;
        ++count;
    }

    // NaN when no reading falls inside the window
    float mean(uint32_t now_ms, uint32_t window_ms) {
        while (count > 0 && now_ms - at_ms[head] > window_ms)
            drop_oldest();
        if (count == 0)
            return NAN;
        float sum = 0.0f;
        for (size_t k = 0; k < count; ++k)
            sum += values[(head + k) % CAPACITY];
        return sum / static_cast<float>(count);
    }

    void clear() {
        head = count = 0;
    }

    size_t size() const {
        return count;
    }

private:
    void drop_oldest() {
        head = (head + 1) % CAPACITY;
        --count;
    }

    uint32_t at_ms[CAPACITY] = {};
    float values[CAPACITY] = {};
    size_t head = 0;
    size_t count = 0;
};

} // namespace temp_web_parse
