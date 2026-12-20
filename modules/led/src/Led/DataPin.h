// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/led/src/Led/DataPin.h
//
// The runtime choice of the LED data pin. FastLED takes the pin of a chipset as a template
// argument, but its ESP32 RMT driver takes it as a plain number: the one-wire WS281x and SK6812
// chipsets are registered on the stored pin through one small class (Led.cpp), as long as
// the build allows that pin (the per-chip list in Config.h). Every other chipset keeps
// XEWE_LED_PIN_DATA. Pure header (standard library only), host-tested.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <iterator>
#include <vector>

#if defined(__has_include)
#if __has_include(<sdkconfig.h>)
#include <sdkconfig.h>
#endif
#endif

#include "Chipsets.h"
#include "Config.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3)
inline constexpr int LED_PIN_CHOICES[] = {XEWE_LED_PIN_CHOICES_S3};
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
inline constexpr int LED_PIN_CHOICES[] = {XEWE_LED_PIN_CHOICES_C6};
#else
inline constexpr int LED_PIN_CHOICES[] = {XEWE_LED_PIN_CHOICES_C3};
#endif

// The chipsets whose data pin is chosen at runtime: the one-wire chips of the WS281x and SK6812
// families. add_leds_on_pin in Led.cpp has a case for each of them (a unit test compares the two
// lists).
constexpr bool led_chipset_pin_selectable(const LEDChipset chipset) {
    switch (chipset) {
    case LEDChipset::NEOPIXEL:
    case LEDChipset::SK6812:
    case LEDChipset::WS2811:
    case LEDChipset::WS2812:
    case LEDChipset::WS2812B:
    case LEDChipset::WS2813:
    case LEDChipset::WS2815:
        return true;
    default:
        return false;
    }
}

// Every pin the data line can be set to, in menu order: the chip's list, then XEWE_LED_PIN_DATA
// when the list does not hold it (a project that sets that pin keeps it selectable).
inline std::vector<int> led_pin_choices() {
    std::vector<int> out(std::begin(LED_PIN_CHOICES), std::end(LED_PIN_CHOICES));
    if (std::find(out.begin(), out.end(), XEWE_LED_PIN_DATA) == out.end())
        out.push_back(XEWE_LED_PIN_DATA);
    return out;
}

inline bool led_pin_allowed(const int pin) {
    const std::vector<int> choices = led_pin_choices();
    return std::find(choices.begin(), choices.end(), pin) != choices.end();
}

// "0, 1, 3" (the pins of led_pin_choices)
inline std::string led_pin_choices_text() {
    std::string text;
    for (const int p : led_pin_choices())
        text += (text.empty() ? "" : ", ") + std::to_string(p);
    return text;
}

// The pin the strip is registered on: the stored pin for a chipset with a pin choice when the
// build allows it, XEWE_LED_PIN_DATA otherwise.
inline int led_pin_effective(const LEDChipset chipset, const int stored) {
    return led_chipset_pin_selectable(chipset) && led_pin_allowed(stored) ? stored
                                                                          : XEWE_LED_PIN_DATA;
}

// "" when the stored pin is used as it is, else the reason it is not (shown by `$led status`)
inline std::string led_pin_note(const LEDChipset chipset, const int stored) {
    if (stored == led_pin_effective(chipset, stored))
        return "";
    if (!led_chipset_pin_selectable(chipset))
        return "pin_data " + std::to_string(stored) +
            " is not used: this chipset keeps the build's pin";
    return "pin_data " + std::to_string(stored) + " is not allowed in this build (" +
        led_pin_choices_text() + "); using the build's pin";
}

// `$led set pin_data <n>` with a number the build does not allow: the refusal line, naming the
// allowed pins and the kept one. "" for every other key and for values the core refuses itself
// (not a number, outside 0..48).
inline std::string led_pin_data_refusal(
    std::string_view key, std::string_view value, const uint8_t kept) {
    if (key != "pin_data")
        return "";
    std::size_t first = 0, last = value.size();
    while (first < last && (value[first] == ' ' || value[first] == '\t'))
        ++first;
    while (last > first && (value[last - 1] == ' ' || value[last - 1] == '\t'))
        --last;
    const std::string token(value.substr(first, last - first));
    char* end = nullptr;
    const long long v = std::strtoll(token.c_str(), &end, 10);
    if (token.empty() || *end != '\0' || v < 0 || v > 48 || led_pin_allowed(static_cast<int>(v)))
        return "";
    return "! Led: pin_data must be one of " + led_pin_choices_text() + "; kept " +
        std::to_string(kept);
}
