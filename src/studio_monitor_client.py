"""Single-owner MON1 client, shared by Studio and cvmctl."""
import errno
import os
import sys
from pathlib import Path
import queue
import subprocess
import threading
import time


class MonitorError(Exception):
    """The monitor rejected a request or the transport failed."""


def processor(info):
    """Decode the processor field in the MON1 banner, independent of capabilities."""
    fields = info.split()
    if len(fields) >= 5 and fields[0] == 'CVM' and fields[2] == 'pico2':
        return {'Cortex-M33': 'Cortex-M33', 'Hazard3': 'Hazard3 (RISC-V)'}.get(fields[3])
    return None


def board_summary(info, port):
    """Report negotiated capabilities independently of Studio's version."""
    fields = info.split()
    version = fields[1] if len(fields) > 1 and fields[0] == 'CVM' else 'unknown'
    board = 'Raspberry Pi Pico 2' if 'pico2' in fields else 'Unknown board'
    cpu = processor(info) or 'unknown processor'
    compatibility = 'Compatible (CELL1)' if 'CELL1' in fields else 'Update monitor UF2 for CELL1'
    debug = 'available' if 'DBG1' in fields and 'CELL1' in fields else 'unavailable'
    execution = 'RAM only' if 'CELL1' in fields else 'unavailable'
    globals_status = ('available' if debug == 'available' and 'GWORD1' in fields
                      else 'monitor update required (GWORD1 and debugger support)')
    return (f'{board} · {cpu} · USB {port}\nMonitor {version} · {compatibility}\n'
            f'Interactive debugging: {debug} · Interactive execution: {execution}\n'
            f'Local variables and parameters: {debug}\n'
            f'Paused global variables: {globals_status}\n'
            'Retained values: ' + ('available' if 'GVALUE1' in fields else 'unavailable (requires GVALUE1)'))


def permission_hint(port):
    """Compare the running process with the account database, read-only."""
    if sys.platform == "win32":
        return ("Close other serial applications and check access in Device Manager. "
                "Windows can report a busy COM port as access denied.")
    if sys.platform.startswith("linux"):
        try:
            import grp
            import pwd
            gid = os.stat(port).st_gid
            group = grp.getgrgid(gid).gr_name
            user = pwd.getpwuid(os.getuid())
            if gid in os.getgroups() or gid == os.getegid():
                return (f"The {group} group is already active. Check the device permissions, "
                        "ACLs and application restrictions.")
            if gid in os.getgrouplist(user.pw_name, user.pw_gid):
                return (f"Your account belongs to {group}, but this session does not. "
                        "Log out of the Linux desktop and back in, then reopen Studio. "
                        "Opening a new terminal usually keeps the old groups.")
            if group == "dialout":
                return ("Your account is missing dialout membership. See the Studio manual "
                        "under USB troubleshooting for group access or a temporary grant.")
            return f"Check device permissions and ask your administrator about access to group {group}."
        except (ImportError, KeyError, OSError, OverflowError):
            pass
    return "Check device permissions and your account's serial access."


def port_error(port, error):
    """Keep distinct open, lock and wire failures actionable in Studio and cvmctl."""
    # pySerial may wrap the original Windows exception without copying errno.
    cause = error.__context__ if isinstance(error.__context__, OSError) else error
    code = cause.errno
    win = getattr(cause, "winerror", None)
    if code in (errno.EBUSY, errno.EAGAIN, errno.EWOULDBLOCK) or win == 32:
        detail = "Port busy. Close other serial monitors, terminals and Studio sessions, then retry."
    elif code in (errno.EACCES, errno.EPERM) or win == 5 or isinstance(cause, PermissionError):
        detail = "Permission denied. " + permission_hint(port)
    elif code == errno.ENOENT or win in (2, 3) or isinstance(cause, FileNotFoundError):
        detail = "Port not found. Check the USB data cable and select the current port after reconnecting."
    elif isinstance(cause, TimeoutError):
        detail = "Monitor timed out. Check the selected port, cable and Pico 2 monitor firmware."
    elif code in (errno.EIO, errno.ENODEV, errno.ENXIO) or isinstance(cause, ConnectionError):
        detail = "USB connection lost. Reconnect the board and check its current port."
    else:
        detail = f"Serial communication failed ({error}). Check the port and reconnect the board."
    return MonitorError(f"{port} — {detail}")


def fingerprint(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


class UsbPort:
    """One explicitly selected CDC port. No enumeration or reset pulses."""

    def __init__(self, port, timeout):
        self.timeout = timeout
        self.closed = False
        if os.name == "nt":
            try:
                import serial
            except ImportError as exc:
                raise MonitorError("Install pyserial to use USB on Windows") from exc
            self.device = serial.Serial(port, 115200, timeout=timeout, write_timeout=timeout)
        else:
            import fcntl
            import termios
            import tty
            self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            try:
                if not os.isatty(self.fd):
                    raise MonitorError("Select a serial terminal device")
                fcntl.flock(self.fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
                self.original = termios.tcgetattr(self.fd)
                tty.setraw(self.fd, termios.TCSANOW)
                settings = termios.tcgetattr(self.fd)
                settings[2] |= termios.CLOCAL | termios.CREAD | termios.HUPCL
                settings[4] = settings[5] = termios.B115200
                termios.tcsetattr(self.fd, termios.TCSANOW, settings)
                termios.tcflush(self.fd, termios.TCIOFLUSH)
            except (OSError, termios.error, MonitorError) as exc:
                os.close(self.fd)
                if isinstance(exc, termios.error):
                    raise OSError(*exc.args) from exc
                raise

    def debug_write(self, data):
        """Send binary DBG1 bytes without line framing or partial writes."""
        if os.name == "nt":
            if self.device.write(data) != len(data):
                raise MonitorError("Incomplete debug write")
            return
        import select
        end = time.monotonic() + self.timeout
        while data:
            left = end - time.monotonic()
            if left <= 0 or not select.select([], [self.fd], [], left)[1]:
                raise MonitorError("USB debug write timed out")
            sent = os.write(self.fd, data)
            if not sent:
                raise MonitorError("USB disconnected")
            data = data[sent:]

    def debug_read(self):
        """Read one bounded chunk. A binary packet can contain newlines."""
        if os.name == "nt":
            data = self.device.read(min(512, self.device.in_waiting or 1))
        else:
            import select
            if not select.select([self.fd], [], [], self.timeout)[0]:
                raise MonitorError("USB debugger timed out")
            data = os.read(self.fd, 512)
        if not data:
            raise MonitorError("USB debugger disconnected or timed out")
        return data

    def exchange(self, data):
        if self.closed:
            raise ConnectionError("Disconnected")
        if os.name == "nt":
            self.device.write(data)
            reply = self.device.read_until(b"\n", 4200)
        else:
            import select
            end = time.monotonic() + self.timeout
            reply = bytearray()
            while data or not reply.endswith(b"\n"):
                left = end - time.monotonic()
                if left <= 0:
                    raise TimeoutError("Incomplete USB reply")
                if len(reply) >= 4200:
                    raise MonitorError("Oversized response. Check the selected port and MON1 firmware.")
                r, w, _ = select.select([] if data else [self.fd],
                                        [self.fd] if data else [], [], left)
                if w:
                    data = data[os.write(self.fd, data):]
                if r:
                    chunk = os.read(self.fd, 4200 - len(reply))
                    if not chunk:
                        raise ConnectionError("USB disconnected")
                    reply.extend(chunk)
        if not reply.endswith(b"\n"):
            raise TimeoutError("USB timeout")
        return bytes(reply)

    def close(self):
        if self.closed:
            return
        self.closed = True
        if os.name == "nt":
            self.device.close()
        else:
            import termios
            try:
                termios.tcsetattr(self.fd, termios.TCSANOW, self.original)
            except (OSError, termios.error):
                pass
            os.close(self.fd)


class Client:
    """Own one hosted or USB peer. Issue requests sequentially from one worker."""

    def __init__(self, tools, flash, timeout=5, oled=0x3c, port=None, desktop=False):
        exe = Path(tools) / ("cvmmon.exe" if os.name == "nt" else "cvmmon")
        self.timeout = timeout
        self.serial = 0
        self.usb = None
        self.port = port
        if port is not None:
            try:
                self.usb = UsbPort(port, timeout)
                if self.usb.exchange(b"SYNC\n").rstrip() != b"MON1 READY":
                    raise MonitorError(f"{port} — Unexpected reply. Check the port and install the Pico 2 MON1 monitor UF2 if needed.")
                if not processor(self.request("INFO")):
                    raise MonitorError(f"{port} — Incompatible firmware. Select a Pico 2 running the Cortex-M33 or Hazard3 monitor UF2.")
            except (OSError, MonitorError) as exc:
                if self.usb:
                    self.close()
                if isinstance(exc, OSError):
                    raise port_error(port, exc) from exc
                raise
            return
        self.replies = queue.Queue()
        self.process = subprocess.Popen(
            [str(exe.resolve()), "--protocol", "--recovery", "--flash", str(flash)] +
            (["--desktop"] if desktop else []) + (["--ssd1306=0x3d"] if oled == 0x3d else []),
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        try:
            for line in self.process.stdout:
                self.replies.put(line)
        finally:
            self.replies.put(b"")

    @property
    def closed(self):
        return self.usb.closed if self.usb else self.process.stdin.closed

    def close(self):
        if self.usb:
            self.usb.close()
            return
        if self.process.stdin.closed:
            return
        try:
            self.process.stdin.close()
        except OSError:
            pass
        try:
            self.process.wait(timeout=1)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def scan(self):
        return self.describe_scan(self.scan_addresses())

    def scan_addresses(self):
        """Probe explicitly. Never treat DEVICES permissions as acknowledgments."""
        if "SCAN1" not in self.request("INFO").split():
            raise MonitorError("Scan unavailable. Update the monitor UF2 for SCAN1. "
                               "Normal Run and Debug do not require scanning.")
        fields = self.request("SCAN").split()
        if not fields or fields[0] != "I2C0":
            raise MonitorError("Invalid I2C scan response")
        addresses = []
        for token in fields[1:]:
            if len(token) != 2 or not all(c in '0123456789abcdefABCDEF' for c in token):
                raise MonitorError("Invalid I2C scan address")
            address = int(token, 16)
            if not 8 <= address < 120:
                raise MonitorError("Reserved I2C address in response")
            if address not in addresses:
                addresses.append(address)
        return tuple(addresses)

    @staticmethod
    def describe_scan(addresses):
        names = {0x3c: "possible SSD1306", 0x3d: "possible SSD1306",
                 0x48: "possible TMP102", 0x38: "possible AHT sensor"}
        lines = []
        for address in addresses:
            lines.append(f"0x{address:02X} ({address}) · {names.get(address, 'unknown device')}")
        return "\n".join(lines) or "No addresses acknowledged. Check power, SDA and SCL."

    def request(self, verb, *args):
        fields = [verb.upper(), *map(str, args)]
        if any(not s or not s.isascii() or not s.isprintable() or " " in s
               for s in fields):
            raise MonitorError("Expected printable ASCII tokens without spaces")
        self.serial += 1
        tag = f"MON1:{self.serial}"
        line = " ".join([tag, *fields])
        if len(line) >= 640:
            raise MonitorError("Request too long")
        try:
            data = (line + "\n").encode()
            if self.usb:
                raw = self.usb.exchange(data)
            else:
                self.process.stdin.write(data)
                self.process.stdin.flush()
                raw = self.replies.get(timeout=self.timeout)
            key, result, payload = raw.decode("ascii").rstrip("\r\n").split(" ", 2)
            if key != tag or result not in ("OK", "ERR"):
                raise ValueError("unexpected reply")
            text = bytes.fromhex(payload).decode("ascii")
        except (OSError, ValueError, queue.Empty, MonitorError) as exc:
            self.close()
            if self.usb:
                if isinstance(exc, OSError):
                    raise port_error(self.port, exc) from exc
                raise MonitorError(f"{self.port} — Invalid MON1 reply. Check the port and monitor firmware, then reconnect.") from exc
            raise MonitorError("Monitor unavailable, busy or invalid reply") from exc
        if result == "ERR":
            raise MonitorError(text)
        return text

    def upload(self, file, name=None, ram=False, cancelled=None, cell=None, pause=False):
        if isinstance(file, bytes):
            data = file
        else:
            with Path(file).open("rb") as source:
                data = source.read(131073)
        if not 0 < len(data) <= 131072:
            raise MonitorError("Expected 1 to 131072 bytes")
        name = "temporary" if ram else name or Path(file).stem
        self.request("BEGIN", name, len(data), fingerprint(data))
        try:
            for offset in range(0, len(data), 256):
                if cancelled and cancelled.is_set():
                    raise InterruptedError()
                self.request("WRITE", offset, data[offset:offset+256].hex())
            if cancelled and cancelled.is_set():
                raise InterruptedError()
            if cell is not None:
                self.request("CELL", cell, "DEBUG" if pause else "RUN")
            else:
                self.request("STAGE" if ram else "COMMIT")
        except (MonitorError, InterruptedError):
            if not self.closed:
                self.request("CANCEL")
            raise
        return "-" if ram else name

    def begin_debug(self, image, cancelled=None):
        """Transfer a fresh RAM image before switching to exclusive DBG1."""
        if not self.usb or "DBG1" not in self.request("INFO").split():
            raise MonitorError(f"{self.port} — Update the Pico 2 monitor UF2 for DBG1 source debugging.")
        self.upload(image, ram=True, cancelled=cancelled)
        self.usb.debug_write(b"DBG1\n")

    def read(self):
        return bytes.fromhex(self.request("READ")[5:])
