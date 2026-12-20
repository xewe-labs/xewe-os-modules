// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/src/TempSource/TempSource.h
#pragma once

#include <cmath>
#include <cstddef>
#include <string>

#include <XeWeCore.h>

#include "Config.h"
#include "Select.h"
#include "TemperatureSource.h"

// The hub the temperature sensors register with. It chooses one active source and passes on only
// that source's readings, so a product listens to one place and an offline sensor never
// overwrites a good reading of another.
class TempSource : public xewe::Module, public TemperatureListener {
public:
    explicit TempSource(xewe::Os& host);

    // Called by a sensor in its constructor. false when the hub is full or the source is known.
    bool add(TemperatureSource& source);
    std::size_t source_count() const {
        return count;
    }
    const TemperatureSource* source(std::size_t index) const;

    // the source being reported, nullptr while none is online
    const TemperatureSource* active() const;
    // the `use` row: "auto" or a source id
    const std::string& get_use() const {
        return use;
    }
    // NaN while no source is online
    float get_temp() const;
    bool is_online() const;
    std::string get_json() const;

    std::string status(const bool verbose = false) const override;
    xewe::Settings settings() const override;
    void begin_routines_required() override;
    void reset(const bool verbose = false, const bool do_restart = true,
        const bool keep_enabled = true) override;

    // sources report here; not for other code
    void on_temperature(const TemperatureSource& source, float celsius, bool online) override;

    // Readings of the active source only. Offline means NaN and false.
    xewe::ListenerSet<TemperatureListener, XEWE_TEMP_SOURCE_LISTENERS_MAX> listeners;
    bool add_listener(TemperatureListener* l) {
        return listeners.add(l);
    }
    bool remove_listener(TemperatureListener* l) {
        return listeners.remove(l);
    }

protected:
    void on_setting_changed(const xewe::SettingDef& def) override;

private:
    void reselect(const TemperatureSource* from, float from_celsius, bool from_online);
    void emit(const TemperatureSource& source, float celsius, bool online);
    bool use_is_known() const;

    void sources_cmd(xewe::span<const std::string> args);
    void use_cmd(xewe::span<const std::string> args);

    std::string use{XEWE_TEMP_SOURCE_USE}; // table row
    TemperatureSource* sources[XEWE_TEMP_SOURCE_MAX_SOURCES] = {};
    std::size_t count{0};
    int active_index{tempsrc::NONE};
};
