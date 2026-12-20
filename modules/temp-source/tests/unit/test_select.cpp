// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/tests/unit/test_select.cpp
// Host test of Select.h and TemperatureSource.h: g++ -std=c++17 -Wall -Wextra -Werror
#include "../../src/TempSource/Select.h"
#include "../../src/TempSource/TemperatureSource.h"

#include <cstdio>
#include <string>

static int checks = 0;
static int failures = 0;

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (expr) {                                                                                \
            std::printf("ok   %s\n", #expr);                                                       \
        } else {                                                                                   \
            ++failures;                                                                            \
            std::printf("FAIL %s (line %d)\n", #expr, __LINE__);                                   \
        }                                                                                          \
    } while (0)

using namespace tempsrc;

static const char* const IDS[] = {"mlx90614", "temp_web", "third"};

// A hub in miniature: the same decide() call and the same bookkeeping as TempSource::reselect,
// with fake sources, to follow a sequence of events.
struct MiniHub {
    const char* use = "auto";
    bool online[3] = {false, false, false};
    float temp[3] = {NAN, NAN, NAN};
    int active = NONE;
    int events = 0;
    int last_source = NONE;
    float last_celsius = NAN;
    bool last_online = false;

    void report(int from, float celsius, bool on) {
        online[from] = on;
        temp[from] = on ? celsius : NAN;
        step(from);
    }
    void set_use(const char* u) {
        use = u;
        step(NONE);
    }
    void step(int from) {
        const Decision d = decide(use, IDS, online, 3, active, from);
        const int previous = active;
        active = d.next;
        switch (d.emit) {
        case Emit::FROM_EVENT:
            emit(d.next, temp[d.next], true);
            break;
        case Emit::CHOSEN_READING:
            emit(d.next, temp[d.next], true);
            break;
        case Emit::OFFLINE:
            emit(previous, NAN, false);
            break;
        case Emit::NOTHING:
            break;
        }
    }
    void emit(int source, float celsius, bool on) {
        ++events;
        last_source = source;
        last_celsius = celsius;
        last_online = on;
    }
};

struct FakeSource : TemperatureSource {
    float value = NAN;
    bool on = false;
    const char* source_id() const override { return "fake"; }
    const char* source_name() const override { return "Fake \"one\""; }
    float get_temp() const override { return on ? value : NAN; }
    bool is_online() const override { return on; }
    std::string detail() const override { return "detail"; }
    std::string get_json() const override {
        return tempsrc::source_json(source_id(), source_name(), on, value, ",\"x\":1");
    }
    bool add_listener(TemperatureListener*) override { return true; }
    bool remove_listener(TemperatureListener*) override { return true; }
};

int main() {
    // ---- auto, first online in registration order
    {
        const bool none[3] = {false, false, false};
        const bool second[3] = {false, true, false};
        const bool both[3] = {true, true, false};
        const bool last[3] = {false, false, true};
        CHECK(pick("auto", IDS, none, 3, NONE) == NONE);
        CHECK(pick("auto", IDS, second, 3, NONE) == 1);
        CHECK(pick("auto", IDS, both, 3, NONE) == 0);
        CHECK(pick("auto", IDS, last, 3, NONE) == 2);
        CHECK(pick("", IDS, both, 3, NONE) == 0);
        CHECK(pick(nullptr, IDS, both, 3, NONE) == 0);
        CHECK(pick("auto", IDS, both, 0, NONE) == NONE);
    }
    // ---- no flapping: the online current source is kept
    {
        const bool both[3] = {true, true, false};
        CHECK(pick("auto", IDS, both, 3, 1) == 1);
        CHECK(pick("auto", IDS, both, 3, 0) == 0);
        const bool only_first[3] = {true, false, false};
        CHECK(pick("auto", IDS, only_first, 3, 1) == 0);
        CHECK(pick("auto", IDS, both, 3, 7) == 0);  // a stale index is ignored
        CHECK(pick("auto", IDS, both, 3, -5) == 0);
    }
    // ---- a named source
    {
        const bool both[3] = {true, true, false};
        const bool first_off[3] = {false, true, false};
        const bool none[3] = {false, false, false};
        CHECK(pick("temp_web", IDS, both, 3, 0) == 1);  // named wins over the current one
        CHECK(pick("temp_web", IDS, both, 3, NONE) == 1);
        CHECK(pick("mlx90614", IDS, first_off, 3, NONE) == 1); // named offline: falls back
        CHECK(pick("mlx90614", IDS, first_off, 3, 1) == 1);
        CHECK(pick("temp_web", IDS, none, 3, 1) == NONE);
        CHECK(pick("nobody", IDS, both, 3, NONE) == 0); // unknown id behaves as auto
    }
    // ---- index_of, valid_use, is_auto
    {
        CHECK(index_of("temp_web", IDS, 3) == 1);
        CHECK(index_of("auto", IDS, 3) == NONE);
        CHECK(index_of("nobody", IDS, 3) == NONE);
        CHECK(valid_use("auto", IDS, 3));
        CHECK(valid_use("", IDS, 3));
        CHECK(valid_use("third", IDS, 3));
        CHECK(!valid_use("nobody", IDS, 3));
        CHECK(!valid_use("third", IDS, 2));
        CHECK(is_auto("auto") && is_auto("") && is_auto(nullptr));
        CHECK(!is_auto("Auto"));
    }
    // ---- decide: the events a listener sees
    {
        MiniHub h;
        h.report(0, 41.5f, true); // first reading
        CHECK(h.active == 0 && h.events == 1 && h.last_source == 0 && h.last_celsius == 41.5f &&
            h.last_online);
        h.report(1, 30.0f, true); // a second source comes online: no steal, no event
        CHECK(h.active == 0 && h.events == 1);
        h.report(1, 31.0f, true); // its readings stay hidden
        CHECK(h.active == 0 && h.events == 1);
        h.report(0, 42.0f, true); // the active source keeps reporting
        CHECK(h.events == 2 && h.last_celsius == 42.0f);
        h.report(0, NAN, false); // the active one goes away: the other takes over with its reading
        CHECK(h.active == 1 && h.events == 3 && h.last_source == 1 && h.last_celsius == 31.0f &&
            h.last_online);
        h.report(0, 43.0f, true); // the first one is back: the second stays active
        CHECK(h.active == 1 && h.events == 3);
        h.report(1, NAN, false); // the active one goes away: the first takes over
        CHECK(h.active == 0 && h.events == 4 && h.last_source == 0 && h.last_celsius == 43.0f);
        h.report(0, NAN, false); // nothing online: one offline event
        CHECK(h.active == NONE && h.events == 5 && h.last_source == 0 && !h.last_online &&
            std::isnan(h.last_celsius));
        h.report(0, NAN, false); // offline again: no repeat
        h.report(1, NAN, false);
        CHECK(h.events == 5);
    }
    {
        MiniHub h;
        h.report(0, 40.0f, true);
        h.report(1, 20.0f, true);
        h.set_use("temp_web"); // switch to the named source: it is announced
        CHECK(h.active == 1 && h.events == 2 && h.last_source == 1 && h.last_celsius == 20.0f);
        h.set_use("temp_web"); // same choice: nothing
        CHECK(h.events == 2);
        h.report(1, NAN, false); // named goes offline: falls back to the other
        CHECK(h.active == 0 && h.events == 3 && h.last_source == 0 && h.last_celsius == 40.0f);
        h.report(1, 21.0f, true); // named is back and wins again
        CHECK(h.active == 1 && h.events == 4 && h.last_celsius == 21.0f);
        h.set_use("auto"); // auto keeps the current one
        CHECK(h.active == 1 && h.events == 4);
    }
    {
        MiniHub h;
        h.set_use("mlx90614"); // nothing online
        CHECK(h.active == NONE && h.events == 0);
        h.report(2, 25.0f, true);
        CHECK(h.active == 2 && h.events == 1);
    }
    // ---- JSON helpers
    {
        CHECK(json_number(23.456f) == "23.46");
        CHECK(json_number(-5.0f) == "-5.00");
        CHECK(json_number(NAN) == "null");
        CHECK(json_number(INFINITY) == "null");
        CHECK(json_escape("a\"b\\c") == "a\\\"b\\\\c");
        CHECK(json_escape("tab\there") == "tab\\u0009here");
        FakeSource f;
        f.on = true;
        f.value = 36.6f;
        CHECK(f.get_json() == "{\"source\":\"fake\",\"name\":\"Fake \\\"one\\\"\",\"online\":true,"
                              "\"temp\":36.60,\"x\":1}");
        f.on = false;
        CHECK(f.get_json() == "{\"source\":\"fake\",\"name\":\"Fake \\\"one\\\"\",\"online\":false,"
                              "\"temp\":null,\"x\":1}");
        CHECK(std::isnan(f.get_temp()));
    }

    if (failures == 0) {
        std::printf("PASSED: %d check(s), 0 failure(s)\n", checks);
        return 0;
    }
    std::printf("FAILED: %d of %d check(s)\n", failures, checks);
    return 1;
}
