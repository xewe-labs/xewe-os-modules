// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-web/src/TempSensorWeb/TempSensorWeb.cpp

#include "TempSensorWeb.h"

#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <cstdio>

namespace {

// Keeps at most `cap` bytes. A longer body makes write() fail, which stops the download.
class BodySink : public Stream {
public:
    explicit BodySink(size_t cap) : cap(cap) {}

    size_t write(uint8_t byte) override {
        return write(&byte, 1);
    }
    size_t write(const uint8_t* data, size_t length) override {
        if (text.size() + length > cap) {
            too_long = true;
            setWriteError(1);
            return 0;
        }
        text.append(reinterpret_cast<const char*>(data), length);
        return length;
    }
    int available() override {
        return 0;
    }
    int read() override {
        return -1;
    }
    int peek() override {
        return -1;
    }

    std::string text;
    bool too_long{false};

private:
    size_t cap;
};

} // namespace

TempSensorWeb::TempSensorWeb(xewe::Os& host, Wifi& wifi_ref, TempSource& temp_source_ref)
    : xewe::Module(host,
          /* id                  */ "temp_web",
          /* name                */ "Temp Sensor Web",
          /* description         */ "Temperature from an HTTP URL that answers with one number",
          /* requires_init_setup */ true,
          /* can_be_disabled     */ true,
          /* has_cli_commands    */ true),
      wifi(wifi_ref), temp_source(temp_source_ref) {
    add_requirement(wifi);
    add_requirement(temp_source);

    register_command({"url", "Set the URL to poll, or \"none\": <url|none>",
        "$temp_web url http://10.0.0.5:8088/temp", 1,
        [this](xewe::span<const std::string> args) { url_cmd(args); }});

    register_command({"read", "Poll the URL now", "$temp_web read", 0,
        [this](xewe::span<const std::string> args) { read_cmd(args); }});

    register_command({"print_json", "Print the reading as JSON", "$temp_web print_json", 0,
        [this](xewe::span<const std::string>) { os.serial.print(get_json()); }});

    temp_source.add(*this);
}

xewe::Settings TempSensorWeb::settings() const {
    static constexpr xewe::SettingDef table[] = {
        xewe::setting<&TempSensorWeb::url>("url", 127, XEWE_TEMP_SENSOR_WEB_URL,
            "http:// URL answering with one number in C, \"\" = off"),
        xewe::setting<&TempSensorWeb::period_ms>(
            "period_ms", 1000, 600000, XEWE_TEMP_SENSOR_WEB_PERIOD_MS, "Poll period, ms"),
        xewe::setting<&TempSensorWeb::avg_ms>("avg_ms", 0, 60000, XEWE_TEMP_SENSOR_WEB_AVG_MS,
            "Report the mean of the readings of this long, ms; 0 = no averaging"),
        xewe::setting<&TempSensorWeb::stale_ms>("stale_ms", 2000, 3600000,
            XEWE_TEMP_SENSOR_WEB_STALE_MS, "No good reading this long counts as offline, ms"),
    };
    return {table, this};
}

void TempSensorWeb::begin_routines_required() {
    publish_url();
    if (!task) {
        TaskHandle_t h = nullptr;
        xTaskCreate(
            &TempSensorWeb::task_entry, "temp_web", XEWE_TEMP_SENSOR_WEB_TASK_STACK, this, 1, &h);
        task = h;
    }
}

void TempSensorWeb::begin_routines_init() {
#ifdef XEWE_TEMP_SENSOR_WEB_URL_PROMPT
    if (!url.empty())
        return; // a URL is stored already
    for (;;) {
        const std::string answer = os.serial.get_string(
            "Temperature URL, http://host:port/path answering with one number in C (empty = off)",
            0, 127);
        if (!temp_web_parse::valid_url(answer)) {
            os.serial.print("! Temp Web: use an http:// URL without spaces, or leave it empty");
            continue;
        }
        if (!answer.empty() && !apply_setting("url", answer))
            os.serial.print("! Temp Web: failed to store the URL");
        return;
    }
#endif
}

void TempSensorWeb::begin_routines_common() {
    os.serial.print(url.empty() ? "Temp Web: no URL; set one with $temp_web url <url>"
                                : "Temp Web: polling " + url);
}

void TempSensorWeb::loop() {
    const uint32_t now = millis();

    const uint32_t seq = fetch_seq.load();
    if (seq != seen_seq) {
        seen_seq = seq;
        const float v = fetched.load();
        if (!std::isnan(v)) {
            last_raw = v;
            window.add(now, v);
            const float avg = window.mean(now, avg_ms);
            temperature = std::isnan(avg) ? v : avg; // avg_ms 0 keeps only this reading
            online = true;
            last_good_ms = now;
            notify();
        }
    }
    if (online && now - last_good_ms > stale_ms) {
        online = false;
        temperature = NAN;
        window.clear();
        notify();
    }

    if (is_disabled() || url.empty())
        return;
    if (!requested_once || now - last_request_ms >= period_ms) {
        requested_once = true;
        last_request_ms = now;
        fetch_now.store(true);
    }
}

void TempSensorWeb::reset(const bool verbose, const bool do_restart, const bool keep_enabled) {
    const bool was_online = online;
    online = false;
    temperature = NAN;
    window.clear();
    // wipes the "temp_web" namespace and reloads the table defaults
    Module::reset(verbose, do_restart, keep_enabled);
    publish_url();
    if (was_online)
        notify();
}

std::string TempSensorWeb::status(const bool verbose) const {
    std::string s = Module::status(false);
    char buf[96];
    if (online)
        snprintf(buf, sizeof(buf), "\nTemperature: %.2f C (mean of %u over %lu ms, last %.2f C)",
            static_cast<double>(temperature), static_cast<unsigned>(window.size()),
            static_cast<unsigned long>(avg_ms), static_cast<double>(last_raw));
    else
        snprintf(buf, sizeof(buf), "\nTemperature: offline");
    s += buf;
    s += "\nLast HTTP status: " + std::to_string(last_http.load());
    s += "\nErrors: " + std::to_string(errors.load());
    if (verbose)
        os.serial.print(s);
    return s;
}

// ---- TemperatureSource --------------------------------------------------------------------------

const char* TempSensorWeb::source_id() const {
    return "temp_web";
}

const char* TempSensorWeb::source_name() const {
    return "Temp Sensor Web";
}

float TempSensorWeb::get_temp() const {
    return (!is_disabled() && online) ? temperature : NAN;
}

bool TempSensorWeb::is_online() const {
    return !is_disabled() && online;
}

std::string TempSensorWeb::detail() const {
    return url.empty() ? std::string("no URL") : url;
}

std::string TempSensorWeb::get_json() const {
    const std::string extra = ",\"url\":\"" + tempsrc::json_escape(url) +
        "\",\"last_http\":" + std::to_string(last_http.load()) +
        ",\"errors\":" + std::to_string(errors.load());
    return tempsrc::source_json(source_id(), source_name(), is_online(), temperature, extra);
}

void TempSensorWeb::on_setting_changed(const xewe::SettingDef& def) {
    if (std::string_view(def.key) == "url") {
        if (!temp_web_parse::valid_url(url)) {
            const std::string kept = url_copy();
            os.serial.print("! Temp Web: use an http:// URL without spaces, or none; kept " +
                (kept.empty() ? std::string("none") : kept));
            apply_setting("url", kept); // put the last good value back
            return;
        }
        publish_url();
        fetch_now.store(true);
    }
}

// ---- internals ----------------------------------------------------------------------------------

void TempSensorWeb::notify() {
    const float t = online ? temperature : NAN;
    const bool on = online;
    listeners.notify([&](TemperatureListener& l) { l.on_temperature(*this, t, on); });
}

void TempSensorWeb::publish_url() {
    std::lock_guard<std::mutex> g(url_lock);
    active_url = url;
}

std::string TempSensorWeb::url_copy() const {
    std::lock_guard<std::mutex> g(url_lock);
    return active_url;
}

void TempSensorWeb::task_entry(void* self) {
    static_cast<TempSensorWeb*>(self)->task_loop();
}

// loop() owns the timing: the task only runs the request it is asked for.
void TempSensorWeb::task_loop() {
    for (;;) {
        if (fetch_now.exchange(false))
            fetch_once();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void TempSensorWeb::fetch_once() {
    const std::string target = url_copy();
    if (target.empty() || !wifi.is_connected())
        return;
    HTTPClient http;
    http.setConnectTimeout(XEWE_TEMP_SENSOR_WEB_TIMEOUT_MS);
    http.setTimeout(XEWE_TEMP_SENSOR_WEB_TIMEOUT_MS);
    float v = NAN;
    if (http.begin(target.c_str())) {
        const int code = http.GET();
        last_http.store(code);
        if (code == HTTP_CODE_OK && http.getSize() <= XEWE_TEMP_SENSOR_WEB_MAX_BODY) {
            BodySink sink(XEWE_TEMP_SENSOR_WEB_MAX_BODY);
            if (http.writeToStream(&sink) >= 0 && !sink.too_long)
                v = temp_web_parse::parse_body(sink.text);
        }
        http.end();
    } else {
        last_http.store(-1);
    }
    if (std::isnan(v))
        errors.fetch_add(1);
    fetched.store(v);
    fetch_seq.fetch_add(1);
}

// ---- commands -----------------------------------------------------------------------------------

void TempSensorWeb::url_cmd(xewe::span<const std::string> args) {
    const std::string value = args[0] == "none" ? "" : args[0];
    if (!temp_web_parse::valid_url(value)) {
        os.serial.print("Use an http:// URL without spaces, or none.");
        return;
    }
    if (!apply_setting("url", value)) {
        os.serial.print("Failed to set the URL (at most 127 characters).");
        return;
    }
    os.serial.print(value.empty() ? "Temp Web off." : "Polling " + value);
}

void TempSensorWeb::read_cmd(xewe::span<const std::string>) {
    if (url.empty()) {
        os.serial.print("No URL; set one with $temp_web url <url>");
        return;
    }
    fetch_now.store(true);
    os.serial.print("Poll requested; $temp_web status shows the result.");
}
