"""Drive the editor and real debugger via a pseudo-terminal, without a display."""
import fcntl
import os
from pathlib import Path
import pty
import select
import struct
import subprocess
import sys
import tempfile
import termios
import time

ROOT = Path(__file__).resolve().parents[2]
STUDIO = ROOT / 'bin/cvmstudio'


def expect(text):
    deadline = time.monotonic() + 8
    data = b''
    while text not in data:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([master], [], [], remaining)[0]:
            raise AssertionError((text, data[-500:]))
        data += os.read(master, 8192)


with tempfile.TemporaryDirectory(dir=ROOT/'build') as temp:
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 20, 62, 0, 0))
    child = subprocess.Popen([sys.executable, STUDIO], stdin=slave, stdout=slave, stderr=slave,
                             env=dict(os.environ, TERM='xterm', HOME=temp))
    try:
        expect(b'Virtual Feather')
        os.write(master, b'jj\n')
        expect(b'^H Help')
        os.write(master, b'\x06Hello\nStudio \x12')
        expect(b'Guest exit 0')
        assert 'Studio Hello' in (Path(temp)/'CVM/hello/hello.c').read_text()
        os.write(master, b'\x04')
        expect(b'cvmdbg>')
        os.write(master, b'break main\nc\nc\nq\n')
        expect(b'Debugger exit 0')
        os.write(master, b'X\x11')
        expect(b'Discard unsaved')
        os.write(master, b'yes\n')
        assert child.wait(timeout=5) == 0
    finally:
        if child.poll() is None:
            child.kill()
            child.wait()
        os.close(master)
        os.close(slave)
