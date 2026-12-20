// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/src/TempSource/TempSource.cpp

#include "TempSource.h"

#include <cstdio>

TempSource::TempSource(xewe::Os& host)
    : xewe::Module(host,
          /* id                  */ "temp",
          /* name                */ "Temp Source",
          /* description         */ "Picks the active temperature source",
          /* requires_init_setup */ false,
          /* can_be_disabled     */ false,
          /* has_cli_commands    */ true) {
    register_command({"sources", "List the registered sources and their readings", "$temp sources",
        0, [this](xewe::span<const std::string> args) { sources_cmd(args); }});

    register_command({"use", "Choose the source: <auto|id>", "$temp use auto", 1,
        [this](xewe::span<const std::string> args) { use_cmd(args); }});

    register_command(
        {"print_json", "Print the active reading and every source as JSON", "$temp print_json", 0,
            [this](xewe::span<const std::string>) { os.serial.print(get_json()); }});
}

xewe::Settings TempSource::settings() const {
    static constexpr xewe::SettingDef table[] = {
        xewe::setting<&TempSource::use>(
            "use", 15, XEWE_TEMP_SOURCE_USE, "auto = first online source, or a source id"),
    };
    return {table, this};
}

bool TempSource::add(TemperatureSource& source) {
    for (std::size_t i = 0; i < count; ++i)
        if (sources[i] == &source)
            return false;
    if (count >= XEWE_TEMP_SOURCE_MAX_SOURCES)
        return false;
    sources[count++] = &source;
    return source.add_listener(this);
}

const TemperatureSource* TempSource::source(std::size_t index) const {
    return index < count ? sources[index] : nullptr;
}

const TemperatureSource* TempSource::active() const {
    if (is_disabled() || active_index < 0 || static_cast<std::size_t>(active_index) >= count)
        return nullptr;
    return sources[active_index];
}

float TempSource::get_temp() const {
    const TemperatureSource* a = active();
    return a ? a->get_temp() : NAN;
}

bool TempSource::is_online() const {
    const TemperatureSource* a = active();
    return a != nullptr && a->is_online();
}

std::string TempSource::get_json() const {
    const TemperatureSource* a = active();
    std::string out = "{\"use\":\"" + tempsrc::json_escape(use) + "\",\"active\":";
    out += a ? "\"" + tempsrc::json_escape(a->source_id()) + "\"" : std::string("null");
    out += std::string(",\"online\":") + (is_online() ? "true" : "false");
    out += ",\"temp\":" + tempsrc::json_number(get_temp());
    out += ",\"sources\":[";
    for (std::size_t i = 0; i < count; ++i) {
        if (i)
            out += ',';
        out += sources[i]->get_json();
    }
    out += "]}";
    return out;
}

void TempSource::begin_routines_required() {
    reselect(nullptr, NAN, false);
}

void TempSource::reset(const bool verbose, const bool do_restart, const bool keep_enabled) {
    // wipes the "temp" namespace and reloads the table default
    Module::reset(verbose, do_restart, keep_enabled);
    reselect(nullptr, NAN, false);
}

std::string TempSource::status(const bool verbose) const {
    std::string s = Module::status(false);
    if (!use_is_known())
        s += " (not registered, using auto)";
    s += "\nSources: " + std::to_string(count);
    const TemperatureSource* a = active();
    char buf[96];
    if (a) {
        snprintf(buf, sizeof(buf), "\nActive: %s\nTemperature: %.2f C", a->source_id(),
            static_cast<double>(a->get_temp()));
    } else {
        snprintf(buf, sizeof(buf), "\nActive: none\nTemperature: offline");
    }
    s += buf;
    if (verbose)
        os.serial.print(s);
    return s;
}

// ---- selection ----------------------------------------------------------------------------------

void TempSource::on_temperature(const TemperatureSource& source, float celsius, bool online) {
    if (is_disabled())
        return;
    reselect(&source, celsius, online);
}

void TempSource::on_setting_changed(const xewe::SettingDef& def) {
    if (std::string_view(def.key) != "use")
        return;
    if (!use_is_known()) {
        os.serial.print(
            "! Temp Source: no source '" + use + "'; use auto or an id from $temp sources");
        apply_setting("use", "auto"); // back to the default, which reselects
        return;
    }
    reselect(nullptr, NAN, false);
}

bool TempSource::use_is_known() const {
    const char* ids[XEWE_TEMP_SOURCE_MAX_SOURCES];
    for (std::size_t i = 0; i < count; ++i)
        ids[i] = sources[i]->source_id();
    return tempsrc::valid_use(use.c_str(), ids, count);
}

// `from` is the source that just reported (nullptr when the choice changed for another reason);
// its reading is taken from the event, because the caller already holds it.
void TempSource::reselect(const TemperatureSource* from, float from_celsius, bool from_online) {
    if (is_disabled())
        return;
    const char* ids[XEWE_TEMP_SOURCE_MAX_SOURCES];
    bool online[XEWE_TEMP_SOURCE_MAX_SOURCES];
    int from_index = tempsrc::NONE;
    for (std::size_t i = 0; i < count; ++i) {
        ids[i] = sources[i]->source_id();
        if (sources[i] == from) {
            from_index = static_cast<int>(i);
            online[i] = from_online && std::isfinite(from_celsius);
        } else {
            online[i] = sources[i]->is_online() && std::isfinite(sources[i]->get_temp());
        }
    }
    const int previous = active_index;
    const tempsrc::Decision d =
        tempsrc::decide(use.c_str(), ids, online, count, previous, from_index);
    active_index = d.next;

    switch (d.emit) {
    case tempsrc::Emit::FROM_EVENT:
        emit(*sources[d.next], from_celsius, true);
        break;
    case tempsrc::Emit::CHOSEN_READING:
        emit(*sources[d.next], sources[d.next]->get_temp(), true);
        break;
    case tempsrc::Emit::OFFLINE:
        emit(*sources[previous], NAN, false); // the one source that was reporting went away
        break;
    case tempsrc::Emit::NOTHING:
        break;
    }
}

void TempSource::emit(const TemperatureSource& source, float celsius, bool online) {
    listeners.notify([&](TemperatureListener& l) { l.on_temperature(source, celsius, online); });
}

// ---- commands -----------------------------------------------------------------------------------

void TempSource::sources_cmd(xewe::span<const std::string>) {
    if (count == 0) {
        os.serial.print("No temperature sources registered.");
        return;
    }
    const TemperatureSource* a = active();
    std::string out;
    for (std::size_t i = 0; i < count; ++i) {
        const TemperatureSource& s = *sources[i];
        char buf[160];
        if (s.is_online())
            snprintf(buf, sizeof(buf), "%s %s: %.2f C, %s\n", &s == a ? "*" : " ", s.source_id(),
                static_cast<double>(s.get_temp()), s.detail().c_str());
        else
            snprintf(buf, sizeof(buf), "%s %s: offline, %s\n", &s == a ? "*" : " ", s.source_id(),
                s.detail().c_str());
        out += buf;
    }
    out += "Sources: " + std::to_string(count) + ", use: " + use;
    os.serial.print(out);
}

void TempSource::use_cmd(xewe::span<const std::string> args) {
    const char* ids[XEWE_TEMP_SOURCE_MAX_SOURCES];
    for (std::size_t i = 0; i < count; ++i)
        ids[i] = sources[i]->source_id();
    if (!tempsrc::valid_use(args[0].c_str(), ids, count)) {
        os.serial.print(
            "! Temp Source: no source '" + args[0] + "'; use auto or an id from $temp sources");
        return;
    }
    if (!apply_setting("use", args[0])) {
        os.serial.print("! Temp Source: failed to set use (at most 15 characters)");
        return;
    }
    os.serial.print("Temp Source: use " + use);
}
