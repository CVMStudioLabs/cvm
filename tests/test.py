"""Compare defined C89 programs with native builds and check failure modes."""
from pathlib import Path
import subprocess
import tempfile
import struct

cases = [Path("examples/primes.c")] + [
    Path("examples/vm") / (name + ".c")
    for name in ("target_layout", "recursion", "globals", "short_circuit",
                 "indirect", "signed", "struct_copy", "switch")
]


def run(*cmd):
    return subprocess.run(cmd, input=b"abcabz\n", capture_output=True, timeout=5)

with tempfile.TemporaryDirectory(dir="build") as folder:
    root = Path(folder)
    image, native = root / "test.cvm", root / "native"

    def compile_c(src):
        return run("bin/cvmcc", src, "-o", image)

    for src in cases:
        name = src.stem
        result = compile_c(src)
        assert result.returncode == 0, (name, result.stderr)
        run("cc", "-std=c89", "-pedantic-errors", src, "-o", native).check_returncode()
        expected, got = run(native), run("bin/cvm", image)
        assert (got.stdout, got.returncode, got.stderr) == (
            expected.stdout, expected.returncode, b""), (name, got, expected)
        print("PASS", name)

    for src in Path("tests/invalid").glob("*.c"):
        assert compile_c(src).returncode == 1, src
    for name, msg in [
        ("divide_zero", b"division by zero"),
        ("null_load", b"invalid memory"),
        ("recursion_limit", b"stack exhausted"),
    ]:
        compile_c(Path("tests/traps") / (name + ".c")).check_returncode()
        result = run("bin/cvm", image)
        assert result.returncode == 125 and msg in result.stderr, result

    raw = image.read_bytes()
    start, data, size = struct.unpack_from("<III", raw, 4)
    pos = 16 + data + start * (4 if raw[:4] == b"CVM2" else 16)
    for bad in (b"xxxx", raw[:-1], raw+b"x", raw[:pos]+b"xxxx"+raw[pos+4:]):
        image.write_bytes(bad)
        assert run("bin/cvm", image).returncode == 125
    print("PASS diagnostics, runtime traps and malformed images")
