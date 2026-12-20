// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-web/src/TempSensorWeb/Config.h
/*
The values of the temp-sensor-web module, in the module Config.h form of XeWeCore's doc/config.md:
slug temp-sensor-web, so every name starts with XEWE_TEMP_SENSOR_WEB_. Pure preprocessor and no
includes. Each value is a fallback: a line in the project's Config.h (an uncommented line of a value
asked at first boot pre-answers that question), a dotenv value behind INJECTED_FROM_DOTENV or
`xewe build --define` wins.
*/
#pragma once

/* ---- start default runtime values ---- */

/* URL that answers GET with one number in C (temp_web/url), string literal, http:// only, up to 127 characters, "" = off; asked at first boot */
#ifndef XEWE_TEMP_SENSOR_WEB_URL
#define XEWE_TEMP_SENSOR_WEB_URL ""
#define XEWE_TEMP_SENSOR_WEB_URL_PROMPT 1
#endif

/* Poll period (temp_web/period_ms), ms, 1000 to 600000 */
#ifndef XEWE_TEMP_SENSOR_WEB_PERIOD_MS
#define XEWE_TEMP_SENSOR_WEB_PERIOD_MS 1000
#endif

/* The reported temperature is the mean of the readings of this long (temp_web/avg_ms), ms, 0 (no averaging) to 60000 */
#ifndef XEWE_TEMP_SENSOR_WEB_AVG_MS
#define XEWE_TEMP_SENSOR_WEB_AVG_MS 10000
#endif

/* No good reading for this long counts as offline (temp_web/stale_ms), ms, 2000 to 3600000 */
#ifndef XEWE_TEMP_SENSOR_WEB_STALE_MS
#define XEWE_TEMP_SENSOR_WEB_STALE_MS 30000
#endif

/* ---- end default runtime values ---- */

/* ---- start compile time defined constants ---- */

/* HTTP connect and read timeout, ms */
#ifndef XEWE_TEMP_SENSOR_WEB_TIMEOUT_MS
#define XEWE_TEMP_SENSOR_WEB_TIMEOUT_MS 2000
#endif

/* Largest response body that is read, bytes; a longer one counts as an error */
#ifndef XEWE_TEMP_SENSOR_WEB_MAX_BODY
#define XEWE_TEMP_SENSOR_WEB_MAX_BODY 64
#endif

/* Listener slots of the sensor's temperature fan-out (xewe::ListenerSet, no heap) */
#ifndef XEWE_TEMP_SENSOR_WEB_LISTENERS_MAX
#define XEWE_TEMP_SENSOR_WEB_LISTENERS_MAX 2
#endif

/* Stack of the fetch task, bytes */
#ifndef XEWE_TEMP_SENSOR_WEB_TASK_STACK
#define XEWE_TEMP_SENSOR_WEB_TASK_STACK 6144
#endif

/* ---- end compile time defined constants ---- */
