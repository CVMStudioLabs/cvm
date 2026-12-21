"""Each hosted monitor test owns a private workspace."""
import subprocess
import sys
import tempfile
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
    else:
        raise ValueError(case)
