"""Package a verified desktop VM image for the current host."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from cvmproject import BIN, require


def _stamp(path):
    require(not path.is_symlink(), 'Choose a destination that is not a symbolic link.')
    if path.exists():
        require(path.is_file(), 'Choose a file name for the executable.')
        info = path.stat()
        return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns
    return None


def _run(run, command):
    result = run(command, capture_output=True, stdin=subprocess.DEVNULL)
    if result.returncode:
        detail = result.stderr.decode(errors='replace').strip()
        raise ValueError(detail or 'Could not package the desktop VM. Check the installed SDK.')
    return result.stdout


def _sign_mac(run, path, runner, payload):
    """Keep the packed trailer immediately before the ad hoc code signature."""
    # Modifying a signed arm64 executable invalidates its signature. Work
    # only on a private copy of the SDK's thin 64-bit Mach-O runner.
    path.write_bytes(runner)
    path.chmod(0o755)
    sign = '/usr/bin/codesign'
    _run(run, [sign, '--remove-signature', path])
    data = bytearray(path.read_bytes())
    require(data[:4] == b'\xcf\xfa\xed\xfe', 'Expected a 64-bit macOS SDK runner.')
    data.extend(bytes((-(len(data) + len(payload))) % 16))
    data.extend(payload)
    # codesign places the signature at the aligned end of __LINKEDIT.
    offset = 32
    for _ in range(struct.unpack_from('<I', data, 16)[0]):
        cmd, size = struct.unpack_from('<II', data, offset)
        if cmd == 0x19 and data[offset+8:offset+24].rstrip(b'\0') == b'__LINKEDIT':
            start = struct.unpack_from('<Q', data, offset+40)[0]
            length = len(data) - start
            struct.pack_into('<Q', data, offset+48, length)
            struct.pack_into('<Q', data, offset+32, (length + 16383) & ~16383)
            break
        offset += size
    else:
        raise ValueError('Missing macOS runner link information.')
    path.write_bytes(data)
    _run(run, [sign, '--force', '--sign', '-', path])
    _run(run, [sign, '--verify', path])
    require(path.read_bytes()[len(data)-len(payload):len(data)] == payload,
            'Signing changed the embedded application.')


class Export:
    """Remember the destination approved by the Save dialog through the build."""
    def __init__(self, session, path):
        require(session.project and session.plan.desktop, 'Choose a Desktop VM project.')
        path = Path(path)
        self.path = path.parent.resolve() / path.name
        stem = session.path.parent/session.plan.output
        protected = [session.path, session.local, *(b.path for b in session.buffers + session.documents)]
        for mode in ('Debug', 'Release'):
            protected.extend(stem.parent/mode/(stem.name + ext)
                             for ext in ('.cvm', '.cvmd', '.cvm.json'))
        require(self.path.resolve() not in {p.resolve() for p in protected},
                'Choose a destination separate from project files and build outputs.')
        require(self.path.suffix.lower() not in ('.c', '.bas', '.h', '.json', '.cvm', '.cvmd', '.cva', '.cvo'),
                'Choose an executable name, not a source or project file.')
        if sys.platform == 'win32':
            require(self.path.suffix.lower() == '.exe', 'Use the .exe extension on Windows.')
        self.stamp = _stamp(self.path)

    def publish(self, image, run):
        runner = BIN/('cvm.exe' if sys.platform == 'win32' else 'cvm')
        packed = _run(run, [runner, '--pack', image])
        size = runner.stat().st_size
        payload = packed[size:]
        require(len(payload) == image.stat().st_size + 24 and payload[-24:-16] == b'CVMAPP01'
                and payload[:-24] == image.read_bytes(), 'Invalid standalone executable from SDK.')
        with tempfile.TemporaryDirectory(dir=self.path.parent) as folder:
            staged = Path(folder)/self.path.name
            if sys.platform == 'darwin':
                _sign_mac(run, staged, packed[:size], payload)
            else:
                staged.write_bytes(packed)
            if os.name != 'nt':
                staged.chmod(0o755)
            require(_stamp(self.path) == self.stamp, 'Destination changed. Export again to confirm.')
            os.replace(staged, self.path)
