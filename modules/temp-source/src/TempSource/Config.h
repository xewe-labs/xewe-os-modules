// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-source/src/TempSource/Config.h
/*
The values of the temp-source module, in the module Config.h form of XeWeCore's doc/config.md: slug
temp-source, so every name starts with XEWE_TEMP_SOURCE_. Pure preprocessor and no includes. Each
value is a fallback: a line in the project's Config.h, a dotenv value behind INJECTED_FROM_DOTENV or
`xewe build --define` wins.
*/
#pragma once

/* ---- start default runtime values ---- */

/* Source to use (temp/use), string literal, up to 15 characters: "auto" or the id of a source */
#ifndef XEWE_TEMP_SOURCE_USE
#define XEWE_TEMP_SOURCE_USE "auto"
#endif

/* ---- end default runtime values ---- */

/* ---- start compile time defined constants ---- */

/* Sources that can register with the hub (a fixed array, no heap) */
#ifndef XEWE_TEMP_SOURCE_MAX_SOURCES
#define XEWE_TEMP_SOURCE_MAX_SOURCES 4
#endif

/* Listener slots of the hub's temperature fan-out (xewe::ListenerSet, no heap) */
#ifndef XEWE_TEMP_SOURCE_LISTENERS_MAX
#define XEWE_TEMP_SOURCE_LISTENERS_MAX 4
#endif

/* ---- end compile time defined constants ---- */
