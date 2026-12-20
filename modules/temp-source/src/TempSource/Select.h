// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/src/TempSource/Select.h
// Standard headers only: tests/unit/test_select.cpp builds this file with the host g++.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace tempsrc {

constexpr int NONE = -1;

inline bool is_auto(const char* use) {
    return use == nullptr || use[0] == '\0' || std::strcmp(use, "auto") == 0;
}

// index of the source whose id is `use`; NONE for "auto" or an id nobody registered
inline int index_of(const char* use, const char* const* ids, std::size_t n) {
    if (is_auto(use))
        return NONE;
    for (std::size_t i = 0; i < n; ++i)
        if (ids[i] != nullptr && std::strcmp(ids[i], use) == 0)
            return static_cast<int>(i);
    return NONE;
}

inline bool valid_use(const char* use, const char* const* ids, std::size_t n) {
    return is_auto(use) || index_of(use, ids, n) != NONE;
}

// The index of the source to report, or NONE when none is online.
//  - A named source that is online wins.
//  - Otherwise the current source stays while it is online, so a source that just came online
//    never takes over from one that is already reporting.
//  - Otherwise the first online source in registration order.
// `current` is the previous result (NONE at the start).
inline int pick(const char* use, const char* const* ids, const bool* online, std::size_t n,
    int current) {
    const int named = index_of(use, ids, n);
    if (named != NONE && online[named])
        return named;
    if (current >= 0 && static_cast<std::size_t>(current) < n && online[current])
        return current;
    for (std::size_t i = 0; i < n; ++i)
        if (online[i])
            return static_cast<int>(i);
    return NONE;
}

enum class Emit : uint8_t {
    NOTHING,        // the event is not for the listeners
    FROM_EVENT,     // pass on the reading that the event carried (the source is the chosen one)
    CHOSEN_READING, // another source took over: pass on its current reading
    OFFLINE         // the source that was reporting went away and no other is online
};

struct Decision {
    int next;  // index of the chosen source, NONE when none is online
    Emit emit; // what to tell the listeners about `previous`
};

// `from` is the index of the source whose event triggered this, NONE when the choice changed for
// another reason (the `use` setting). `online` already holds the state that the event carried.
inline Decision decide(const char* use, const char* const* ids, const bool* online, std::size_t n,
    int previous, int from) {
    const int next = pick(use, ids, online, n, previous);
    if (next != NONE) {
        if (next == from)
            return {next, Emit::FROM_EVENT};
        return {next, next != previous ? Emit::CHOSEN_READING : Emit::NOTHING};
    }
    return {NONE, previous != NONE ? Emit::OFFLINE : Emit::NOTHING};
}

} // namespace tempsrc
