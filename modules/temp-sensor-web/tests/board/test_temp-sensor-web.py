"""Temp Sensor Web module tests. Run through a harness: `python -m xewe test --module temp-sensor-web`.

Hardware preconditions: provisioned board (first boot done, every first-boot prompt answered).
test_reads_a_url needs a reachable HTTP URL that answers with one number, for example
`python3 -m http.server` serving a file that holds `47.5`: set XEWE_TEST_TEMP_WEB_URL to it and
XEWE_TEST_TEMP_WEB_VALUE to the number (default 47.5). The board must be on WiFi to read it.
"""

import os

import pytest

ID = "temp_web"
NAME = "Temp Sensor Web"  # module.properties name == C++ name argument


def _url(serial):
    return serial.command(f"${ID} get url", expect=r"url=(\S*)", timeout=5)[1]


def _restore(serial, url):
    if url:
        serial.command(f"${ID} url {url}", expect=r"Polling ", timeout=5)
    else:
        serial.command(f"${ID} url none", expect=r"Temp Web off\.", timeout=5)


def test_compiles(compiled):
    # build of the harness firmware (this module selected) for the session chip
    assert compiled.is_file()


def test_status(serial):
    serial.command(
        f"${ID} status", expect=rf"{NAME} module (enabled|disabled)", timeout=5
    )
    serial.expect(r"url: ", timeout=5)
    serial.expect(r"period_ms: 1000|period_ms: \d+", timeout=5)
    serial.expect(r"Temperature: (offline|-?\d+\.\d\d C)", timeout=5)
    serial.expect(r"Last HTTP status: -?\d+", timeout=5)
    serial.expect(r"Errors: \d+", timeout=5)


def test_settings_table(serial):
    serial.command(f"${ID} get period_ms", expect=r"period_ms=\d+", timeout=5)
    serial.command(
        f"${ID} set period_ms 5",
        expect=rf"! \${ID} set period_ms: expected",
        timeout=5,
    )
    serial.command(
        f"${ID} set nope 1", expect=rf"! \${ID}: no setting 'nope'", timeout=5
    )
    serial.command(f"${ID} schema", expect=r'\{"end":"temp_web","count":4\}', timeout=5)


def test_print_json(serial):
    serial.command(
        f"${ID} print_json",
        expect=r'\{"source":"temp_web","name":"Temp Sensor Web","online":(true|false),"temp":(null|-?\d+\.\d\d),"url":"',
        timeout=5,
    )


def test_url_validation_and_undo(serial):
    old = _url(serial)
    try:
        for bad in ("https://10.0.0.5/temp", "10.0.0.5/temp", "ftp://host/x"):
            serial.command(
                f"${ID} url {bad}",
                expect=r"Use an http:// URL without spaces, or none\.",
                timeout=5,
            )
        serial.command(
            f"${ID} set url ftp://host/x",
            expect=r"! Temp Web: use an http:// URL without spaces, or none; kept",
            timeout=5,
        )
        serial.command(
            f"${ID} url http://127.0.0.1:9/temp",
            expect=r"Polling http://127\.0\.0\.1:9/temp",
            timeout=5,
        )
        serial.command(
            f"${ID} get url", expect=r"url=http://127\.0\.0\.1:9/temp", timeout=5
        )
        serial.command(f"${ID} url none", expect=r"Temp Web off\.", timeout=5)
        serial.command(
            f"${ID} read",
            expect=r"No URL; set one with \$temp_web url <url>",
            timeout=5,
        )
    finally:
        _restore(serial, old)


def test_reads_a_url(serial):
    url = os.environ.get("XEWE_TEST_TEMP_WEB_URL")
    if not url:
        pytest.skip(
            "needs XEWE_TEST_TEMP_WEB_URL (an http:// URL answering with one number)"
        )
    value = float(os.environ.get("XEWE_TEST_TEMP_WEB_VALUE", "47.5"))
    old = _url(serial)
    try:
        serial.command(f"${ID} url {url}", expect=r"Polling ", timeout=5)
        serial.command(
            f"${ID} read",
            expect=r"Poll requested; \$temp_web status shows the result\.",
            timeout=5,
        )
        reading = "offline"
        for _ in range(200):
            reading = serial.command(
                f"${ID} status",
                expect=r"Temperature: (offline|-?\d+\.\d\d C)",
                timeout=5,
            )[1]
            if reading != "offline":
                break
        assert reading != "offline", "no reading from the URL"
        assert abs(float(reading.split()[0]) - value) < 1.0
        serial.command(
            f"${ID} print_json", expect=r'"online":true,"temp":-?\d+\.\d\d', timeout=5
        )
    finally:
        _restore(serial, old)
