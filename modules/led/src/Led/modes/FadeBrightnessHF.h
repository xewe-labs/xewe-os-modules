// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/led/src/Led/modes/FadeBrightnessHF.h
#pragma once

#include "Mode.h"

// id 7 "Brightness Fade HF": the noise shimmer of Brightness Fade on a colour that glides. A
// colour change (retarget_rgb / retarget_hsv) only moves the target; the shown colour eases
// toward it every frame with the time constant `glide_ms` (real elapsed time, so the glide does
// not depend on the frame rate), in RGB with float precision. The noise time keeps running across
// colour changes, and the shimmer scales the RGB value in 16-bit steps, so hue never steps.
class FadeBrightnessHF : public Mode {
public:
    explicit FadeBrightnessHF(const std::map<std::string, uint16_t>& params);

    void loop(CRGB* leds, uint16_t num_leds) override;

    // the target colour
    std::array<uint8_t, 3> get_rgb() override;

    bool retarget_rgb(const std::array<uint8_t, 3>& rgb) override;
    bool retarget_hsv(uint8_t hue, uint8_t sat) override;

private:
    void glide_toward_target();

    uint32_t counter;
    std::array<float, 3> target;
    std::array<float, 3> shown;
    uint32_t last_ms;
    bool started;
};
