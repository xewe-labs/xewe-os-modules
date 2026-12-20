"""Temp Source module tests. Run through a harness: `python -m xewe test --module temp-source`.

Hardware preconditions: provisioned board (first boot done, every first-boot prompt answered). The
sensor modules need not be selected; with none, the hub lists no sources.
"""

ID = "temp"
NAME = "Temp Source"  # module.properties name == C++ name argument


def test_compiles(compiled):
    # build of the harness firmware (this module selected) for the session chip
    assert compiled.is_file()


def test_status(serial):
    serial.command(
        f"${ID} status", expect=rf"{NAME} module (enabled|disabled)", timeout=5
    )
    serial.expect(r"use: \S+", timeout=5)
    serial.expect(r"Sources: \d+", timeout=5)
    serial.expect(r"Active: (none|\S+)", timeout=5)
    serial.expect(r"Temperature: (offline|-?\d+\.\d\d C)", timeout=5)


def test_sources(serial):
    serial.command(
        f"${ID} sources",
        expect=r"Sources: \d+, use: \S+|No temperature sources registered\.",
        timeout=5,
    )


def test_use_and_undo(serial):
    serial.command(f"${ID} get use", expect=r"use=(\S+)", timeout=5)
    try:
        serial.command(f"${ID} use auto", expect=r"Temp Source: use auto", timeout=5)
        serial.command(f"${ID} get use", expect=r"use=auto", timeout=5)
        serial.command(
            f"${ID} use no_such_source",
            expect=r"! Temp Source: no source 'no_such_source'",
            timeout=5,
        )
        serial.command(f"${ID} get use", expect=r"use=auto", timeout=5)
        serial.command(
            f"${ID} set use no_such_source",
            expect=r"! Temp Source: no source 'no_such_source'",
            timeout=5,
        )
        serial.command(f"${ID} get use", expect=r"use=auto", timeout=5)
    finally:
        serial.command(f"${ID} use auto", expect=r"Temp Source: use auto", timeout=5)


def test_settings_table(serial):
    serial.command(f"${ID} schema", expect=r'\{"end":"temp","count":1\}', timeout=5)
    serial.command(
        f"${ID} set nope 1", expect=r"! \$temp: no setting 'nope'", timeout=5
    )


def test_print_json(serial):
    serial.command(
        f"${ID} print_json",
        expect=r'\{"use":"\w+","active":(null|"\w+"),"online":(true|false),"temp":(null|-?\d+\.\d\d),"sources":\[',
        timeout=5,
    )
