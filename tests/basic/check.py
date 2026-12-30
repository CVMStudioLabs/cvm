"""Compile one independent BASIC fixture in both build modes."""
from pathlib import Path
import sys, subprocess, tempfile
src = Path(sys.argv[1])
tools = src.parents[2]/'bin'
with tempfile.TemporaryDirectory() as tmp:
    image = Path(tmp)/'program.cvm'
    for flag in ['-g', '-O2']:
        cmd = [tools/'cvmcc', flag, src, '-lperipherals', '-lfixed', '-lm', '-lguest', '-o', image]
        if src.stem.startswith("pico_") or src.stem == "real_sensor":
            cmd.insert(1, "--basic-pico2")
        result = subprocess.run(cmd, text=True, capture_output=True, timeout=10)
        if src.with_suffix('.err').exists():
            assert result.returncode and src.with_suffix('.err').read_text().strip() in result.stderr, result
            continue
        assert not result.returncode, result.stderr
        flags = ['--files'] if src.stem == 'file_roundtrip' else []
        if src.stem.startswith("pico_") or src.stem == "real_sensor":
            flags = ['--target', 'sim-pico2', '--ram', '131072', '--registers', '2048', '--frames', '256']
            if src.stem in ("pico_sensor", "real_sensor"):
                flags += ['--tmp102', '-2', '--ssd1306=0x3d']
        run = subprocess.run([tools/'cvm', *flags, image], cwd=tmp, input='77\n', text=True, capture_output=True, timeout=5)
        if src.stem.startswith("trap_"):
            assert run.returncode and "index out of bounds" in run.stdout, run
            assert "unexpected side effect" not in run.stdout, run
            continue
        assert not run.returncode and run.stdout == src.with_suffix('.txt').read_text(), run
        if src.stem == 'inspect' and flag == '-g':
            commands = ('break inspect.bas:5\nc\nlocals\np ARR(1,0)\np msg$\n'
                        'p N MOD 3 = 1 AND n <> 0\np arr(3,0)\n'
                        'watch ARR(1,0)\ninfo watches\nq\n')
            debug = subprocess.run([tools/'cvmdbg', image], cwd=tmp, input=commands,
                                   text=True, capture_output=True, check=True, timeout=5)
            for item in ['arr = {{0, 0}, {42, 0}', 'msg = "Hello"', '> 42', '> "Hello"',
                         '> 1', 'invalid expression', '#1 w address']:
                assert item in debug.stderr, debug
