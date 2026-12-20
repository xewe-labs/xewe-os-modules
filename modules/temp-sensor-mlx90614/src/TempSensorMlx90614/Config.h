// SPDX-FileCopyrightText: 2026 Maxim Dokukin (maxdokukin.com)
// SPDX-License-Identifier: GPL-3.0-only
// xewe-os-modules/modules/temp-sensor-mlx90614/src/TempSensorMlx90614/Config.h
/*
The values of the temp-sensor-mlx90614 module, in the module Config.h form of XeWeCore's
doc/config.md: slug temp-sensor-mlx90614, so every name starts with XEWE_TEMP_SENSOR_MLX90614_. Pure
preprocessor and no includes. Each value is a fallback: a line in the project's Config.h (an
uncommented line of a value asked at first boot pre-answers that question), a dotenv value behind
INJECTED_FROM_DOTENV or `xewe build --define` wins.
*/
#pragma once

/* ---- start default runtime values ---- */

/* I2C address of the sensor (mlx90614/addr), 1 to 127 */
#ifndef XEWE_TEMP_SENSOR_MLX90614_ADDR
#define XEWE_TEMP_SENSOR_MLX90614_ADDR 0x5A
#endif

/* I2C SDA GPIO (mlx90614/sda), 0 to 255, 255 = none; asked at first boot */
#ifndef XEWE_TEMP_SENSOR_MLX90614_SDA
#define XEWE_TEMP_SENSOR_MLX90614_SDA 255
#define XEWE_TEMP_SENSOR_MLX90614_SDA_PROMPT 1
#endif

/* I2C SCL GPIO (mlx90614/scl), 0 to 255, 255 = none; asked at first boot */
#ifndef XEWE_TEMP_SENSOR_MLX90614_SCL
#define XEWE_TEMP_SENSOR_MLX90614_SCL 255
#define XEWE_TEMP_SENSOR_MLX90614_SCL_PROMPT 1
#endif

/* ---- end default runtime values ---- */

/* ---- start compile time defined constants ---- */

/* Listener slots of the sensor's temperature fan-out (xewe::ListenerSet, no heap) */
#ifndef XEWE_TEMP_SENSOR_MLX90614_LISTENERS_MAX
#define XEWE_TEMP_SENSOR_MLX90614_LISTENERS_MAX 2
#endif

/* Poll period while the sensor answers, ms */
#ifndef XEWE_TEMP_SENSOR_MLX90614_POLL_MS
#define XEWE_TEMP_SENSOR_MLX90614_POLL_MS 500
#endif

/* Poll period while no sensor answers, ms */
#ifndef XEWE_TEMP_SENSOR_MLX90614_OFFLINE_POLL_MS
#define XEWE_TEMP_SENSOR_MLX90614_OFFLINE_POLL_MS 5000
#endif

/* Wire timeout of a read, ms */
#ifndef XEWE_TEMP_SENSOR_MLX90614_WIRE_TIMEOUT_MS
#define XEWE_TEMP_SENSOR_MLX90614_WIRE_TIMEOUT_MS 50
#endif

/* Time budget of `$mlx90614 scan`, ms */
#ifndef XEWE_TEMP_SENSOR_MLX90614_SCAN_BUDGET_MS
#define XEWE_TEMP_SENSOR_MLX90614_SCAN_BUDGET_MS 1500
#endif

/* Wire timeout per probe during `$mlx90614 scan`, ms */
#ifndef XEWE_TEMP_SENSOR_MLX90614_SCAN_PROBE_MS
#define XEWE_TEMP_SENSOR_MLX90614_SCAN_PROBE_MS 10
#endif

/* ---- end compile time defined constants ---- */
