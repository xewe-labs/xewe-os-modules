"""Temp Source module unit tests: pure logic on the developer machine, no board and no build.
Run through a harness: `python -m xewe test --module temp-source --unit-only`.
"""

import re
import shutil
import subprocess

import pytest

from xewe.testing import module_dir

ID = "temp"
NAME = "Temp Source"  # module.properties name == C++ name argument
MODULE_DIR = module_dir(
    __file__
)  # modules/<slug>/, also when run from build/modules/tests/<slug>/unit/
SRC = MODULE_DIR / "src" / "TempSource"
PURE = {"cmath", "cstddef", "cstdint", "cstdio", "cstring", "string"}


@pytest.mark.unit
def test_properties_match_source():
    props = dict(
        l.split("=", 1)
        for l in (MODULE_DIR / "module.properties").read_text().splitlines()
        if "=" in l
    )
    cpp = (MODULE_DIR / "src" / props["folder"] / f"{props['folder']}.cpp").read_text()
    assert props["id"] == ID and f'"{ID}"' in cpp and f'"{NAME}"' in cpp
    assert props["declare"] == "TempSource temp_source(os);"
    assert props["depends_modules"] == "" and props["depends_libraries"] == ""


@pytest.mark.unit
def test_row_takes_the_config_default():
    cpp = (SRC / "TempSource.cpp").read_text()
    assert '"use", 15, XEWE_TEMP_SOURCE_USE,' in cpp
    config = (SRC / "Config.h").read_text()
    assert '#define XEWE_TEMP_SOURCE_USE "auto"' in config


@pytest.mark.unit
def test_select_unit_gpp(tmp_path):
    """tests/unit/test_select.cpp: auto, named, fallback, no flapping, the events a listener sees."""
    gpp = shutil.which("g++")
    if gpp is None:
        pytest.skip("g++ not installed")
    exe = tmp_path / "test_select"
    src = MODULE_DIR / "tests" / "unit" / "test_select.cpp"
    subprocess.run(
        [gpp, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-o", str(exe), str(src)],
        check=True,
    )
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
    assert int(re.search(r"PASSED: (\d+) check", run.stdout)[1]) >= 45


@pytest.mark.unit
def test_pure_headers_stay_pure():
    for name in ("Select.h", "TemperatureSource.h"):
        includes = set(
            re.findall(r"#include [<\"]([^>\"]+)[>\"]", (SRC / name).read_text())
        )
        assert includes <= PURE, (name, includes - PURE)


@pytest.mark.unit
def test_hub_uses_the_pure_decision_and_no_json_library():
    text = "".join(p.read_text() for p in SRC.iterdir())
    assert "tempsrc::decide(" in (SRC / "TempSource.cpp").read_text()
    assert "ArduinoJson" not in text
