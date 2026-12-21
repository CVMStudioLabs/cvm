"""Each hosted monitor test owns a private workspace."""
import subprocess
import sys
import tempfile
from images import image, checksum, sample
from pathlib import Path

exe, case = sys.argv[1:3]


def shell(commands, *options):
    return subprocess.run([exe, "--batch", *options], input=commands, text=True,
                          capture_output=True, check=True, timeout=5, cwd=work).stdout


with tempfile.TemporaryDirectory() as work:
    if case == "shell":
        output = shell("help\ninfo\nmem\nquit\ninvalid\n")
        assert "CVM1 CVM2" in output and "ram=131072" in output
        assert "ERR" not in output and "CVM>" not in output
    elif case == "bad_line":
        result = shell("x" * 650 + "\ninfo extra\nmem\n")
        assert result.count("ERR") == 2 and "frames=256" in result
    elif case == "flash":
        opts = ("--flash", "bank")
        assert shell("autorun -\n", *opts) == "OK\n"
        Path(work, "bank.tmp").write_bytes(b"interrupted")
        assert shell("dir\n", *opts) == "END\n"
        Path(work, "bank").write_bytes(b"broken")
        assert subprocess.run([exe, *opts], cwd=work, input=b"").returncode == 2
    elif case == "load":
        opts = ("--flash", "bank")
        Path(work, "ok").write_bytes(sample)
        Path(work, "bad").write_bytes(image((255, 0, 0, 0)))
        assert shell("load a ok\nload a bad\nverify a\n", *opts).splitlines()[1].startswith("ERR")
        assert shell("verify a\ndir\n", *opts).startswith("OK\na 96")
    elif case == "upload":
        data = sample.hex()
        result = shell(f"begin a 96 {checksum(sample)}\nwrite 0 {data}\ncommit\nverify a\n")
        assert result == "OK\n" * 4, result
    elif case == "partial":
        result = shell("begin a 131073 0\nbegin a 2 0\nwrite 1 ab\nwrite 0 0z\n"
                       "commit\nwrite 0 abcd\ncommit\ncancel\ndir\n")
        assert result.count("ERR") == 5 and result.endswith("OK\nEND\n"), result
    elif case == "xmodem":
        import binascii
        block = sample.ljust(128, b"\x1a")
        frame = bytes([1, 1, 254]) + block + binascii.crc_hqx(block, 0).to_bytes(2, "big")
        stream = b"xmodem a 96\n" + frame[:-2] + bytes(2) + frame * 2 + b"\x04verify a\n"
        reply = subprocess.check_output([exe, "--batch"], input=stream, cwd=work, timeout=4)
        assert reply == b"C\x15\x06\x06\x06OK\nOK\n", reply
    elif case in ("run", "trap", "loop", "console", "boot"):
        Path(work, "app").write_bytes(sample)
        prefix = "load demo app\nrun demo\n"
        if case == "run":
            result = shell(prefix + "status\nrestart\nstatus\n")
            assert result.count("result=42") == 2, result
        if case == "trap":
            Path(work, "bad").write_bytes(image((11, 0, 1, 2)))
            result = shell("load bad bad\nrun bad\nstatus\n" + prefix + "status\n")
            assert "trapped" in result and "result=42" in result, result
        if case == "loop":
            Path(work, "app").write_bytes(image((32, 0, 1, 0), (27, 2, 0, 0)))
            result = shell(prefix + "pause\nstatus\ndelete demo\ncontinue\nstop\nstatus\n")
            assert "paused" in result and "ERR" in result and "stopped" in result, result
        if case == "console":
            Path(work, "app").write_bytes(image((33, 0, 0, 0), (32, 1, 0, 0), (31, 0, 0, 0)))
            assert "DATA ff" in shell("input ff\n" + prefix + "read\n")
        if case == "boot":
            args = ("--flash", "bank")
            shell("load demo app\nautorun demo\n", *args)
            assert "result=42" in shell("status\n", *args)
            assert "idle" in shell("status\n", *args, "--recovery")
    elif case == "wire":
        peer = subprocess.Popen([exe, "--protocol"], stdin=subprocess.PIPE,
                                stdout=subprocess.PIPE, cwd=work)
        def request(line):
            for chunk in (line[:3], line[3:] + "\n"):
                peer.stdin.write(chunk.encode())
                peer.stdin.flush()
            return peer.stdout.readline().decode()
        assert request("MON2:1 DIR").startswith("MON1:0 ERR")
        assert request("MON1:1 LOAD name path").startswith("MON1:1 ERR")
        assert request(f"MON1:2 BEGIN app 96 {checksum(sample)}").startswith("MON1:2 OK")
        line = "MON1:3 WRITE 0 " + sample.hex()
        assert request(line) == request(line) == "MON1:3 OK 4f4b\n"
        assert "ERR" in request("MON1:3 CANCEL")
        assert "OK" in request("MON1:4 COMMIT")
        assert "OK" in request("MON1:4 COMMIT")
        assert "ERR" in request(line)
        assert request("x" * 800).startswith("MON1:0 ERR")
        peer.stdin.close()
        assert peer.wait(timeout=3) == 0
    elif case == "disconnect":
        args = ("--flash", "bank")
        shell("begin bad 96 1\nwrite 0 abcd\n", *args)
        assert shell("dir\n", *args) == "END\n"
    elif case == "cli":
        ctl = [sys.executable, str(Path(exe).with_name("cvmctl"))]
        Path(work, "two words.cvm").write_bytes(sample)
        def invoke(*args):
            return subprocess.check_output([*ctl, *args], cwd=work, timeout=4)
        assert invoke("upload", "two words.cvm", "demo").strip() == b"demo"
        assert invoke("list").startswith(b"demo 96")
        assert b"SSD1306@3d" in invoke("--ssd1306=0x3d", "devices")
        assert invoke("run", "demo") == b""
        assert invoke("delete", "demo").strip() == b"OK"
    elif case == "debug":
        Path(work, "app").write_bytes(sample)
        result = shell("load demo app\ndebug demo\nstep\nbreak 3\ncontinue\n"
                       "status\nregs\nbreak 0\nstep\nstatus\n")
        assert "breakpoint app=demo pc=3" in result, result
        assert "R0=0000002a" in result and "result=42" in result, result
    elif case == "agent":
        import struct
        Path(work, "app").write_bytes(sample)
        args = ("--flash", "bank")
        assert shell("load demo app\n", *args) == "OK\n"
        agent = [exe, *args, "--agent", "demo"]
        hello = subprocess.check_output(agent, input=b"Q", cwd=work, timeout=4)
        assert hello == b"DBG1" + struct.pack("<4I", checksum(sample), 131072, 2048, 256)
        assert subprocess.run(agent, input=b"R", cwd=work, capture_output=True).returncode != 0
        assert shell("verify demo\n", *args) == "OK\n"
    elif case == "backpressure":
        Path(work, "busy").write_bytes(image((32, 0, 1, 0), (27, 2, 0, 0)))
        result = shell("load spam busy\nrun spam\n" + "info\n" * 40 + "status\nstop\nstatus\n")
        assert "pending=4096" in result and "dropped=0 " not in result and "stopped" in result
    elif case == "exclusive":
        args = [exe, "--flash", "bank", "--batch"]
        with subprocess.Popen(args, cwd=work, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as peer:
            peer.stdin.write(b"mem\n")
            peer.stdin.flush()
            assert peer.stdout.readline().startswith(b"ram=")
            assert subprocess.run(args, cwd=work, input=b"", capture_output=True,
                                  timeout=4).returncode == 2
            peer.stdin.close()
            assert peer.wait(timeout=4) == 0
        assert shell("dir\n", "--flash", "bank") == "END\n"
    else:
        raise ValueError(case)
