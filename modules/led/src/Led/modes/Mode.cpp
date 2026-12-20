// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/led/src/Led/modes/Mode.cpp

#include "Mode.h"

ModeConfig::ModeConfig(
    uint8_t init_id, std::string init_name, std::initializer_list<ModeParamSpec> custom_params)
    : id(init_id), name(std::move(init_name)) {
    params.reserve(custom_params.size());
    for (const ModeParamSpec& spec : custom_params) {
        params.push_back({spec.key, spec.display_name, spec.min_value, spec.max_value,
            spec.default_value, spec.step_value, spec.type});
    }
}

Mode::Mode(ModeConfig mode_config, const std::map<std::string, uint16_t>& params)
    : config(std::move(mode_config)) {
    // a value given for a key overrides the table default and becomes the live value
    for (auto& param : config.params) {
        auto it = params.find(param.key);
        if (it != params.end()) {
            param.default_value = it->second;
        }
    }
}

bool Mode::retarget_rgb(const std::array<uint8_t, 3>&) {
    return false;
}

bool Mode::retarget_hsv(uint8_t, uint8_t) {
    return false;
}

void Mode::set_param_value(std::string_view name, uint16_t value) {
    for (auto& param : config.params) {
        if (param.key == name) {
            param.default_value = value;
            return;
        }
    }
}

uint8_t Mode::get_id() const {
    return config.id;
}

std::string_view Mode::get_name() const {
    return config.name;
}

std::vector<ModeParam> Mode::get_params() const {
    return config.params;
}

const ModeConfig& Mode::get_config() const {
    return config;
}

uint16_t Mode::get_param(std::string_view key) const {
    for (const auto& p : config.params) {
        if (p.key == key) {
            return p.default_value;
        }
    }
    return 0;
}
