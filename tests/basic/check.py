"""Compile one independent BASIC fixture in both build modes."""
from pathlib import Path
import sys, subprocess, tempfile
src = Path(sys.argv[1])
tools = src.parents[2]/'bin'
with tempfile.TemporaryDirectory() as tmp:
    image = Path(tmp)/'program.cvm'
    for flag in ['-g', '-O2']:
        cmd = [tools/'cvmcc', flag, src, '-lperipherals', '-lfixed', '-lm', '-lguest', '-o', image]
        if src.stem.startswith("pico_"):
            cmd.insert(1, "--basic-pico2")
        result = subprocess.run(cmd, text=True, capture_output=True, timeout=10)
        if src.with_suffix('.err').exists():
            assert result.returncode and src.with_suffix('.err').read_text().strip() in result.stderr, result
            continue
        assert not result.returncode, result.stderr
        flags = ['--files'] if src.stem == 'file_roundtrip' else []
        if src.stem.startswith("pico_"):
            flags = ['--target', 'sim-pico2', '--ram', '131072', '--registers', '2048', '--frames', '256']
            if src.stem == 'pico_sensor':
                flags += ['--tmp102', '-2', '--ssd1306=0x3d']
        run = subprocess.run([tools/'cvm', *flags, image], cwd=tmp, input='77\n', text=True, capture_output=True, timeout=5)
        if src.stem.startswith("trap_"):
            assert run.returncode and "index out of bounds" in run.stdout, run
            continue
        assert not run.returncode and run.stdout == src.with_suffix('.txt').read_text(), run
