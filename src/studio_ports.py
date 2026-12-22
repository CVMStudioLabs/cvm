"""Suggest Pico SDK CDC ports from OS metadata without opening a serial device."""
from pathlib import Path
import plistlib
import subprocess
import sys

PICO_CDC = (0x2e8a, 0x0009)


def linux_ports(root):
    """Find the USB parent of each ACM interface in sysfs."""
    for tty in root.glob('ttyACM*'):
        device = tty / 'device' / '..'
        try:
            ids = tuple(int((device / key).read_text().strip(), 16)
                        for key in ('idVendor', 'idProduct'))
        except (OSError, ValueError):
            continue  # Device removed or unreadable.
        if ids == PICO_CDC:
            yield '/dev/' + tty.name


def apple_ports(nodes, pico=False):
    """Associate each callout node with its nearest USB device."""
    for node in nodes:
        match = pico
        if 'idVendor' in node:
            match = (node['idVendor'], node.get('idProduct')) == PICO_CDC
        path = node.get('IOCalloutDevice')
        if match and isinstance(path, str) and path.startswith('/dev/cu.'):
            yield path
        yield from apple_ports(node.get('IORegistryEntryChildren', []), match)


def candidates():
    """An unavailable registry or driver must never block manual entry."""
    try:
        if sys.platform.startswith('linux'):
            ports = linux_ports(Path('/sys/class/tty'))
        elif sys.platform == 'darwin':
            raw = subprocess.check_output(
                ['/usr/sbin/ioreg', '-a', '-r', '-c', 'IOUSBHostDevice', '-l'],
                stderr=subprocess.DEVNULL, timeout=2)
            ports = apple_ports(plistlib.loads(raw))
        elif sys.platform == 'win32':
            from serial.tools.list_ports import comports
            ports = (p.device for p in comports() if (p.vid, p.pid) == PICO_CDC)
        else:
            return []
        return sorted(set(ports))
    except (OSError, ImportError, ValueError, plistlib.InvalidFileException,
            subprocess.SubprocessError):
        return []
