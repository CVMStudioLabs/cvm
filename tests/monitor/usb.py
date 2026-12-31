"""Drive the board endpoint over a real pseudo-terminal, without a USB device."""
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import tty

peer, tools, case = sys.argv[1:]
sys.path.insert(0, tools)
from studio_monitor_client import Client, MonitorError
from images import sample

master, slave = pty.openpty()
tty.setraw(slave)
port = os.ttyname(slave)
proc = subprocess.Popen([peer, case], stdin=master, stdout=master)
tools = Path(tools)
try:
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp, "demo.cvm")
        path.write_bytes(sample)
        if case.startswith("aht"):
            with Client(tools, None, port=port) as client:
                assert "SLEEP1" in client.request("INFO").split()
                assert "38" in client.request("DEVICES").split("allowed=")[1].split(",")
            source = Path(__file__).resolve().parents[2] / "examples/peripherals/aht30.c"
            code, message = {
                "aht30": (0, b"25.0 C\n50.0 % RH\n" * 4 + b"-0.3 C\n39.3 % RH\n"),
                "aht_live": (0, b"25.0 C\n50.0 % RH\n" * 4 + b"-0.3 C\n39.3 % RH\n"
                             + b"25.0 C\n50.0 % RH\n"),
                "aht_f": (0, b"77.0 F\n50.0 % RH\n" * 4 + b"31.5 F\n39.3 % RH\n"
                          + b"77.0 F\n50.0 % RH\n"),
                "aht_busy": (4, b"AHT30: measurement timeout\n"),
                "aht_bad": (6, b"AHT30: bad checksum\n"),
                "aht_absent": (2, b"AHT30: check 0x38, power, SDA and SCL\n")
            }["aht_live" if case == "aht_eco" else case]
            flags = []
            if case == "aht30":
                flags = ["-DAHT30_SAMPLES=5"]
            elif case == "aht_eco":
                flags = ["-DAHT30_ECO=1", "-DAHT30_SAMPLES=7", "-DAHT30_STATUS=1"]
                message += b"25.0 C\n50.0 % RH\n"
            elif case == "aht_f":
                flags = ["-DAHT30_SAMPLES=6", "-DAHT30_FAHRENHEIT=1"]
            for opt in ("-O0", "-O2"):
                subprocess.run([tools/"cvmcc", opt, *flags, source, "-lperipherals", "-lguest",
                                "-o", path], check=True)
                if case == "aht_live":
                    with Client(tools, None, port=port) as client:
                        client.request("RUN", client.upload(path, ram=True))
                        output = bytearray()
                        for _ in range(5000):
                            output.extend(client.read())
                            if len(output) >= len(message):
                                break
                        assert output.startswith(message), output
                        assert client.request("STATUS").startswith("running ")
                        client.request("STOP")
                    continue
                result = subprocess.run([sys.executable, tools/"cvmctl", "--port", port,
                                         "try", path], capture_output=True, check=True)
                assert result.stdout == message, result
                assert f"result={code} ".encode() in result.stderr, result
        elif case in ("blink", "thermometer", "oled_check", "missing"):
            guest = "thermometer" if case == "missing" else case
            src = Path(__file__).resolve().parents[2] / "examples" / "simulation"
            subprocess.run([tools / "cvmcc", "-g", src / (guest + ".c"), "-lperipherals",
                            "-lfixed", "-o", path], check=True)
            cmd = [sys.executable, tools / "cvmctl", "--port", port]
            volatile = subprocess.check_output(cmd + ["try", path])
            assert subprocess.check_output(cmd + ["list"]) == b"END\n"
            subprocess.check_call(cmd + ["upload", path])
            result = subprocess.run(cmd + ["run", "demo"], capture_output=True, check=True)
            assert volatile == result.stdout
            assert b"result=0 " in result.stderr, result
            expected = {"blink": b"LED on\nLED off\n" * 2,
                        "thermometer": b"25 C\n" * 5,
                        "missing": b"sensor unavailable\n" * 5,
                        "oled_check": b"OLED pattern sent\n"}
            assert result.stdout == expected[case], result
        elif case in ("checked", "bounds"):
            src = Path(__file__).with_name(case + ".bas")
            cmd = [sys.executable, tools / "cvmctl", "--port", port]
            for level in ("-O0", "-O2"):
                subprocess.run([tools / "cvmcc", "--basic-pico2", level, src, "-lguest",
                                "-o", path], check=True)
                run = subprocess.run(cmd + ["try", path], capture_output=True, check=True)
                if case == "checked":
                    assert not run.stdout and b"result=42 " in run.stderr, run
                else:
                    assert run.stdout == b"BASIC array index out of bounds\n", run
                    assert b"result=1 " in run.stderr, run
                assert subprocess.check_output(cmd + ["list"]) == b"END\n"
        elif case == "cells":
            from studio_repl import Session
            with Client(tools, None, port=port) as client:
                client.upload(path)
                before = client.request("CHECKSUM", "demo")
            for language in ("c", "basic"):
                session = Session(language, "usb", port)
                board = session.line(":board")
                assert port in board and "CELL1" in board and "GP25" in board, board
                try:
                    if language == "c":
                        session.line("#include <hal/board.h>")
                        session.line("gpio_toggle(CVM_LED_GREEN);")
                        assert session.line("gpio_get(CVM_LED_GREEN)") == "1\n"
                        session.line("int x = 21;")
                        expression = "x * 2"
                    else:
                        session.line("GPIO_TOGGLE LED_GREEN")
                        assert session.line("PRINT GPIO_GET(LED_GREEN)") == "1\n"
                        session.line("DIM x = 21")
                        expression = "PRINT x * 2"
                    for prefix in (0, session.prefix):
                        try:
                            session.peer.upload(b"bad", ram=True, cell=prefix)
                        except MonitorError as exc:
                            assert ("session mismatch" if not prefix else "bad magic") in str(exc)
                        else:
                            raise AssertionError("invalid cell accepted")
                    session.line(":debug")
                    assert "Paused at" in session.line(expression)
                    assert session.line(":continue") == "42\n"
                    assert session.peer.request("CHECKSUM", "demo") == before
                    assert session.peer.request("DIR") == "demo 96\nEND"
                finally:
                    session.close()
        elif case == "source":
            with Client(tools, None, port=port) as client:
                client.begin_debug(path)
                def receive(n):
                    data = b""
                    while len(data) < n:
                        data += client.usb.debug_read()
                    assert len(data) == n
                    return data
                assert receive(20)[:4] == b"DBG1"
                client.usb.debug_write(b"R")
                state = receive(42)
                assert state[:9] == b"S" + bytes(8)
                client.usb.debug_write(b"Q")
                assert client.request("STATUS").startswith("idle ")
                assert client.request("DIR") == "END"
        elif case.startswith("scan"):
            with Client(tools, None, port=port) as client:
                if case == "scan_busy":
                    try:
                        client.scan()
                    except MonitorError as error:
                        assert "held low" in str(error)
                    else:
                        raise AssertionError("busy bus accepted")
                elif case == "scan_empty":
                    assert "No addresses" in client.scan()
                else:
                    result = client.scan()
                    assert "0x3D (61)" in result and "0x3C" not in result
                    assert "possible TMP102" in result and "unknown device" in result
                    assert client.scan() == result
                    client.upload(path, ram=True)
                    client.request("DEBUG", "-")
                    try:
                        client.scan()
                    except MonitorError as error:
                        assert "stop guest" in str(error)
                    else:
                        raise AssertionError("scan while paused")
                    client.request("STOP")
                assert client.request("DIR") == "END"
        elif case == "old":
            from unittest.mock import patch
            with Client(tools, None, port=port) as client:
                with patch.object(client, "request", return_value="pico2 Cortex-M33 MON1") as wire:
                    try:
                        client.begin_debug(path)
                    except MonitorError as error:
                        assert "Update" in str(error)
                    else:
                        raise AssertionError("legacy monitor accepted")
                    wire.assert_called_once_with("INFO")
                    wire.reset_mock()
                    try:
                        client.scan()
                    except MonitorError as error:
                        assert "SCAN1" in str(error)
                    else:
                        raise AssertionError("legacy monitor probed")
                    wire.assert_called_once_with("INFO")
        elif case == "debug":
            with Client(tools, None, port=port) as client:
                client.upload(path)
                client.request("DEBUG", "demo")
                client.request("STEP")
                assert "depth=0" in client.request("REGS")
                client.request("CONTINUE")
                assert "result=42" in client.request("STATUS")
        elif case == "reconnect":
            with Client(tools, None, port=port) as client:
                client.request("BEGIN", "a", 1, 2)
                os.write(slave, b"MON1:4 WRI\x04")
            with Client(tools, None, port=port) as client:
                client.upload(path)
                assert "demo 96" in client.request("DIR")
        elif case == "reject":
            with Client(tools, None, port=port) as client:
                client.upload(path)
                path.write_bytes(b"invalid")
                try:
                    client.upload(path)
                except MonitorError:
                    pass
                else:
                    raise AssertionError("invalid replacement accepted")
                client.request("VERIFY", "demo")
                assert "demo 96" in client.request("DIR")
finally:
    proc.terminate()
    proc.wait()
    os.close(master)
    os.close(slave)
