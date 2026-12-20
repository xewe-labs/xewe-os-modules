// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/led/src/Led/modes/FadeBrightnessHF.cpp

#include "FadeBrightnessHF.h"

#include <cmath>

namespace {

// a channel closer than this to its target (of 255) is set to it, so the glide ends exactly
constexpr float kSnapDistance = 0.004f;

std::array<float, 3> to_float(const std::array<uint8_t, 3>& rgb) {
    return {static_cast<float>(rgb[0]), static_cast<float>(rgb[1]), static_cast<float>(rgb[2])};
}

} // namespace

FadeBrightnessHF::FadeBrightnessHF(const std::map<std::string, uint16_t>& params)
    : Mode(ModeConfig(7, "Brightness Fade HF",
               {
                   {"hue", "Hue", 0, 255, 0, 1, 'b'},
                   {"sat", "Saturation", 0, 255, 255, 1, 'b'},
                   {"glide_ms", "Glide", 0, 10000, 1500, 100, 'a'},
                   {"speed", "Speed", 1, 50, 2, 1, 'a'},
                   {"noise_step", "Density", 1, 255, 10, 1, 'a'},
                   {"min_bright", "Min Brightness", 0, 255, 10, 1, 'a'},
               }),
          params),
      counter(0), last_ms(0), started(false) {
    target = to_float(xewe::color::hsv_to_rgb(
        {static_cast<uint8_t>(get_param("hue")), static_cast<uint8_t>(get_param("sat")), 255}));
    shown = target;
}

std::array<uint8_t, 3> FadeBrightnessHF::get_rgb() {
    return {static_cast<uint8_t>(target[0]), static_cast<uint8_t>(target[1]),
        static_cast<uint8_t>(target[2])};
}

bool FadeBrightnessHF::retarget_rgb(const std::array<uint8_t, 3>& rgb) {
    target = to_float(rgb);
    const std::array<uint8_t, 3> hsv = xewe::color::rgb_to_hsv(rgb);
    set_param_value("hue", hsv[0]);
    set_param_value("sat", hsv[1]);
    return true;
}

bool FadeBrightnessHF::retarget_hsv(uint8_t hue, uint8_t sat) {
    target = to_float(xewe::color::hsv_to_rgb({hue, sat, 255}));
    set_param_value("hue", hue);
    set_param_value("sat", sat);
    return true;
}

// shown += (target - shown) * (1 - e^(-dt / glide)): the exponential ease of a first-order
// filter, whose result after a given time does not depend on how many frames it took
void FadeBrightnessHF::glide_toward_target() {
    const uint32_t now_ms = millis();
    const uint32_t elapsed_ms = started ? now_ms - last_ms : 0;
    last_ms = now_ms;
    started = true;

    const uint16_t glide_ms = get_param("glide_ms");
    const float gain =
        glide_ms == 0 ? 1.0f : 1.0f - std::exp(-static_cast<float>(elapsed_ms) / glide_ms);

    for (std::size_t c = 0; c < 3; ++c) {
        shown[c] += (target[c] - shown[c]) * gain;
        if (std::fabs(target[c] - shown[c]) < kSnapDistance)
            shown[c] = target[c];
    }
}

void FadeBrightnessHF::loop(CRGB* leds, uint16_t num_leds) {
    glide_toward_target();

    const uint16_t noise_step = get_param("noise_step");
    const uint8_t min_bright = get_param("min_bright");

    // the colour as 16-bit channels (255 -> 65535), scaled by the 16-bit brightness of each pixel
    uint32_t colour16[3];
    for (std::size_t c = 0; c < 3; ++c)
        colour16[c] = static_cast<uint32_t>(std::lround(std::fmin(shown[c], 255.0f) * 257.0f));

    for (int i = 0; i < num_leds; i++) {
        // inoise8(uint16_t x, uint16_t y): the 32-bit counter is truncated to 16 bits here
        const uint8_t noise = inoise8(i * noise_step, counter);
        const uint32_t level = constrain(map(noise, 0, 255, min_bright, 255), 0, 255);
        const uint32_t bright = level * 257u;
        uint8_t channel[3];
        for (std::size_t c = 0; c < 3; ++c) {
            // two 16-bit values multiply to at most 65535 * 65535 < 2^32; the top byte is the
            // output, so a full-brightness pixel keeps its channel exactly (c * 257 * 65535 >> 24
            // is c for every 8-bit c)
            channel[c] = static_cast<uint8_t>((colour16[c] * bright) >> 24);
        }
        leds[i] = CRGB(channel[0], channel[1], channel[2]);
    }

    counter += get_param("speed");
}
