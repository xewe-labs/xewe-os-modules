"""MLX90614 module unit tests: pure logic on the developer machine, no board and no build.
Run through a harness: `python -m xewe test --module temp-sensor-mlx90614 --unit-only`.
"""

import re
import shutil
import subprocess

import pytest

from xewe.testing import module_dir

ID = "mlx90614"
NAME = "MLX90614"  # module.properties name == C++ name argument
MODULE_DIR = module_dir(
    __file__
)  # modules/<slug>/, also when run from build/modules/tests/<slug>/unit/
SRC = MODULE_DIR / "src" / "TempSensorMlx90614"
PREFIX = "XEWE_TEMP_SENSOR_MLX90614_"
SETTING_KEY = re.compile(r'xewe::setting<[^>]*>\s*\(\s*"([^"]*)"')


def _cpp():
    return (SRC / "TempSensorMlx90614.cpp").read_text()


def mlx_celsius(lsb: int, msb: int):
    """Python mirror of mlx90614_fx::raw_to_celsius: None for an error reply."""
    if msb & 0x80:
        return None
    return ((msb << 8) | lsb) * 0.02 - 273.15


@pytest.mark.unit
def test_properties_match_source():
    props = dict(
        l.split("=", 1)
        for l in (MODULE_DIR / "module.properties").read_text().splitlines()
        if "=" in l
    )
    cpp = (MODULE_DIR / "src" / props["folder"] / f"{props['folder']}.cpp").read_text()
    assert props["id"] == ID and f'"{ID}"' in cpp and f'"{NAME}"' in cpp
    assert (
        props["declare"] == "TempSensorMlx90614 temp_sensor_mlx90614(os, temp_source);"
    )
    assert props["depends_modules"] == "temp-source"
    assert props["depends_libraries"] == ""


@pytest.mark.unit
def test_rows_take_the_config_defaults():
    cpp = _cpp()
    runtime = (
        (SRC / "Config.h")
        .read_text()
        .split("/* ---- end default runtime values ---- */")[0]
    )
    keys = SETTING_KEY.findall(cpp)
    assert keys == ["addr", "sda", "scl"]
    assert all(1 <= len(k) <= 15 for k in keys)
    for key in keys:
        assert f"#define {PREFIX}{key.upper()} " in runtime, key
        assert f"{PREFIX}{key.upper()}," in cpp, key
    # an unset pin is the default, and both pins are asked at first boot
    assert (
        f"#define {PREFIX}SDA 255" in runtime and f"#define {PREFIX}SCL 255" in runtime
    )
    assert (
        f"#define {PREFIX}SDA_PROMPT 1" in runtime
        and f"#define {PREFIX}SCL_PROMPT 1" in runtime
    )


@pytest.mark.unit
def test_value_mapping():
    assert mlx_celsius(0xFF, 0xFF) is None  # glitched bus: never 1037.5 C
    assert abs(mlx_celsius(0x8D, 0x3A) - 26.63) < 0.01
    assert abs(mlx_celsius(0xFF, 0x7F) - 382.19) < 0.01
    assert (
        max(mlx_celsius(lo, hi) for hi in range(0x80) for lo in (0, 0xFF)) < 383
    )  # no valid word reads as > 383 C


@pytest.mark.unit
def test_convert_unit_gpp(tmp_path):
    """tests/unit/test_convert.cpp: raw -> C with the error flag, address validation, scan error streak."""
    gpp = shutil.which("g++")
    if gpp is None:
        pytest.skip("g++ not installed")
    exe = tmp_path / "test_convert"
    src = MODULE_DIR / "tests" / "unit" / "test_convert.cpp"
    subprocess.run(
        [gpp, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-o", str(exe), str(src)],
        check=True,
    )
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
    assert int(re.search(r"PASSED: (\d+) check", run.stdout)[1]) >= 28


@pytest.mark.unit
def test_convert_header_stays_pure():
    includes = re.findall(r"#include\s*[<\"]([^>\"]+)", (SRC / "Convert.h").read_text())
    assert includes and all(re.fullmatch(r"c[a-z]+|string", i) for i in includes), (
        includes
    )


@pytest.mark.unit
def test_source_rules():
    cpp = _cpp()
    header = (SRC / "TempSensorMlx90614.h").read_text()
    assert "ArduinoJson" not in cpp + header
    assert "mlx90614_fx::raw_to_celsius" in cpp  # values go through the pure header
    assert "Wire.setTimeOut(XEWE_TEMP_SENSOR_MLX90614_WIRE_TIMEOUT_MS)" in cpp
    assert "temp_source.add(*this)" in cpp and "add_requirement(temp_source)" in cpp
    # scan is bounded
    assert "XEWE_TEMP_SENSOR_MLX90614_SCAN_BUDGET_MS" in cpp
    assert "MAX_BUS_ERRORS_IN_A_ROW" in cpp
    # an offline state is announced once, not on every poll
    assert "if (!sensor_online && reported && !reported_online)" in cpp
    # the ambient value stays an extra, in the accessor and in the JSON
    assert "float get_ambient_temp() const" in header and 'ambient_temp\\"' in cpp
