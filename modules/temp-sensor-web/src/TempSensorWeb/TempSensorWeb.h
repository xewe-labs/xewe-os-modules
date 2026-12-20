// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-web/src/TempSensorWeb/TempSensorWeb.h
#pragma once

#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

#include <XeWeCore.h>

#include "../TempSource/TempSource.h"
#include "../Wifi/Wifi.h"
#include "Config.h"
#include "ParseBody.h"

// Polls an HTTP URL that answers with one number (C). The request runs in its own task, so a slow
// or dead host never blocks loop(). Registers with the TempSource hub.
class TempSensorWeb : public xewe::Module, public TemperatureSource {
public:
    TempSensorWeb(xewe::Os& host, Wifi& wifi_ref, TempSource& temp_source_ref);

    void begin_routines_required() override;
    void begin_routines_init() override;
    void begin_routines_common() override;
    void loop() override;
    void reset(const bool verbose = false, const bool do_restart = true,
        const bool keep_enabled = true) override;
    std::string status(const bool verbose = false) const override;
    xewe::Settings settings() const override;

    // TemperatureSource: NaN while disabled, unset, or stale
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

protected:
    void on_setting_changed(const xewe::SettingDef& def) override;

private:
    static void task_entry(void* self);
    void task_loop();
    void fetch_once();
    void notify();
    std::string url_copy() const;
    void publish_url();

    void url_cmd(xewe::span<const std::string> args);
    void read_cmd(xewe::span<const std::string> args);

    Wifi& wifi;
    TempSource& temp_source;
    xewe::ListenerSet<TemperatureListener, XEWE_TEMP_SENSOR_WEB_LISTENERS_MAX> listeners;

    std::string url{XEWE_TEMP_SENSOR_WEB_URL}; // table rows; the task reads active_url, never these
    uint32_t period_ms{XEWE_TEMP_SENSOR_WEB_PERIOD_MS};
    uint32_t avg_ms{XEWE_TEMP_SENSOR_WEB_AVG_MS};
    uint32_t stale_ms{XEWE_TEMP_SENSOR_WEB_STALE_MS};

    // written by the task, read by loop()
    std::atomic<float> fetched{NAN};
    std::atomic<uint32_t> fetch_seq{0};
    std::atomic<uint32_t> errors{0};
    std::atomic<int> last_http{0};
    std::atomic<bool> fetch_now{false};

    uint32_t seen_seq{0};
    float last_raw{NAN}; // the latest reading, before averaging
    temp_web_parse::WindowAverage window;
    uint32_t last_good_ms{0};
    uint32_t last_request_ms{0};
    bool requested_once{false};
    bool online{false};
    float temperature{NAN};
    std::string active_url; // the task's copy of `url`, under url_lock
    mutable std::mutex url_lock;
    void* task{nullptr};
};
