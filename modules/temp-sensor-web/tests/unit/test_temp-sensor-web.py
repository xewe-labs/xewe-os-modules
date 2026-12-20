"""Temp Sensor Web module unit tests: pure logic on the developer machine, no board and no build.
Run through a harness: `python -m xewe test --module temp-sensor-web --unit-only`.
"""

import re
import shutil
import subprocess

import pytest

from xewe.testing import module_dir

ID = "temp_web"
NAME = "Temp Sensor Web"  # module.properties name == C++ name argument
MODULE_DIR = module_dir(
    __file__
)  # modules/<slug>/, also when run from build/modules/tests/<slug>/unit/
SRC = MODULE_DIR / "src" / "TempSensorWeb"
PURE = {"cctype", "cmath", "cstddef", "cstdint", "cstdlib", "string"}
SETTING_KEY = re.compile(r'xewe::setting<[^>]*>\s*\(\s*"([^"]*)"')


def _cpp():
    return (SRC / "TempSensorWeb.cpp").read_text()


@pytest.mark.unit
def test_properties_match_source():
    props = dict(
        l.split("=", 1)
        for l in (MODULE_DIR / "module.properties").read_text().splitlines()
        if "=" in l
    )
    cpp = (MODULE_DIR / "src" / props["folder"] / f"{props['folder']}.cpp").read_text()
    assert props["id"] == ID and f'"{ID}"' in cpp and f'"{NAME}"' in cpp
    assert props["declare"] == "TempSensorWeb temp_sensor_web(os, wifi, temp_source);"
    assert props["depends_modules"] == "wifi,temp-source"
    assert props["depends_libraries"] == ""


@pytest.mark.unit
def test_rows_take_the_config_defaults():
    cpp = _cpp()
    config = (SRC / "Config.h").read_text()
    runtime = config.split("/* ---- end default runtime values ---- */")[0]
    keys = SETTING_KEY.findall(cpp)
    assert keys == ["url", "period_ms", "avg_ms", "stale_ms"]
    for key in keys:
        assert f"#define XEWE_TEMP_SENSOR_WEB_{key.upper()} " in runtime, key
        assert f"XEWE_TEMP_SENSOR_WEB_{key.upper()}," in cpp, key
    assert "#define XEWE_TEMP_SENSOR_WEB_URL_PROMPT 1" in runtime


@pytest.mark.unit
def test_loop_never_does_http():
    """The request runs in the fetch task; loop() only raises fetch_now."""
    body = _cpp().split("void TempSensorWeb::loop() {")[1].split("\n}\n")[0]
    assert "http" not in body.lower()
    assert "fetch_now.store(true)" in body


@pytest.mark.unit
def test_uses_wifi_module_and_bounds_the_body():
    cpp = _cpp()
    assert "wifi.is_connected()" in cpp
    assert "WiFi.status()" not in cpp
    assert "add_requirement(wifi)" in cpp and "add_requirement(temp_source)" in cpp
    assert "temp_source.add(*this)" in cpp
    assert "XEWE_TEMP_SENSOR_WEB_MAX_BODY" in cpp
    assert "getString" not in cpp
    assert "ArduinoJson" not in cpp + (SRC / "TempSensorWeb.h").read_text()


@pytest.mark.unit
def test_parse_body_unit_gpp(tmp_path):
    """tests/unit/test_parse_body.cpp: one number with whitespace, range, garbage rejected,
    the URL check and the window average."""
    gpp = shutil.which("g++")
    if gpp is None:
        pytest.skip("g++ not installed")
    exe = tmp_path / "test_parse_body"
    src = MODULE_DIR / "tests" / "unit" / "test_parse_body.cpp"
    subprocess.run(
        [gpp, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-o", str(exe), str(src)],
        check=True,
    )
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
    assert int(re.search(r"PASSED: (\d+) check", run.stdout)[1]) >= 36


@pytest.mark.unit
def test_parse_header_stays_pure():
    includes = set(
        re.findall(r"#include [<\"]([^>\"]+)[>\"]", (SRC / "ParseBody.h").read_text())
    )
    assert includes <= PURE, includes - PURE
