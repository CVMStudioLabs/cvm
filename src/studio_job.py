"""Process ownership and asynchronous debugger transport."""
import codecs
from contextlib import contextmanager
import os
from pathlib import Path
import queue
import subprocess
import threading

from studio_session import decode
from studio_monitor_client import Client, MonitorError
from cvmproject import BIN


class Job:
    """One build and optional guest. Only the Tk thread touches widgets."""
    def __init__(self, session, action, messages, input_data):
        self.input_data = input_data
        self.session, self.action, self.messages = session, action, messages
        self.cancelled = threading.Event()
        self.child = None
        self.arguments = ''
        self.interactive = False
        self.realtime = False
        self.files = False
        self.export = None
        self.port = None
        self.port_failed = False
        self.sites = {}
        self.lines = queue.Queue(32)

    def stop(self):
        self.cancelled.set()
        if self.child and self.child.poll() is None:
            self.child.kill()

    def run(self, command, **kwargs):
        if self.cancelled.is_set():
            raise InterruptedError()
        if "--budget" not in command:
            stage = 'Compiling and linking…'
            if '--verify' in command:
                stage = 'Verifying image…'
            elif '--pack' in command or command[0] == '/usr/bin/codesign':
                stage = 'Packaging executable…'
            self.messages.put(('stage', stage))
            with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE) as child:
                self.child = child
                if self.cancelled.is_set():
                    self.stop()
                out, err = child.communicate()
                if self.cancelled.is_set():
                    raise InterruptedError()
                return subprocess.CompletedProcess(command, child.returncode, out, err)
        if self.realtime:
            snapshot = Path(command[command.index('--snapshot') + 1])
            command = [command[0], '--real-time', *command[1:]]
        if self.files:
            command = [command[0], '--files', *command[1:]]
        with subprocess.Popen(command, cwd=self.session.path.parent if self.files else None,
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE,
                              env=dict(os.environ, CVM_STUDIO_CONSOLE='1')) as child:
            self.child = child
            if self.cancelled.is_set():
                self.stop()
            self.messages.put(('running', self.interactive))
            buffers = [bytearray(), bytearray()]
            readers = [threading.Thread(target=self.stream, args=args) for args in
                       [(child.stdout, 'guest', buffers[0]), (child.stderr, 'stderr', buffers[1])]]
            for reader in readers:
                reader.start()
            writer = threading.Thread(target=self.feed, args=(child,))
            writer.start()
            if self.realtime:
                self.watch_board(child, snapshot)
            child.wait()
            writer.join()
            for reader in readers:
                reader.join()
            return subprocess.CompletedProcess(command, child.returncode, *buffers)

    def watch_board(self, child, snapshot):
        """Sample complete frames at most 30 times a second, off the Tk thread."""
        previous = None
        while not self.cancelled.wait(.034) and child.poll() is None:
            try:
                data = snapshot.read_bytes()
            except OSError:
                continue  # First delay has not been reached yet.
            if data == previous or not data.endswith(b'\n') or b'\x1eboard ' not in data:
                continue
            previous = data
            for record in data.split(b'\x1e')[1:]:
                key, value = record.decode('ascii').strip().split(' ', 1)
                self.messages.put((key, value))

    def feed(self, child):
        try:
            with child.stdin as pipe:
                pipe.write(self.input_data)
                pipe.flush()
                while self.interactive and child.poll() is None:
                    try:
                        line = self.lines.get(timeout=0.1)
                    except queue.Empty:
                        continue
                    if line is None:
                        break
                    pipe.write(line)
                    pipe.flush()
        except OSError:
            pass  # The program can exit without consuming all its input.

    def stream(self, pipe, key, tail):
        decoder = codecs.getincrementaldecoder('utf-8')('replace')
        while True:
            data = pipe.read1(8192)
            tail.extend(data)
            del tail[:-131072]
            text = decoder.decode(data, final=not data)
            if text:
                self.messages.put((key, text))
            if not data:
                return

    def guest_output(self, stream):
        # A multibyte character can straddle pipe reads in either runner.
        self.stream(stream, 'guest', bytearray())

    @contextmanager
    def usb_client(self):
        """Forget a failed connection, but keep the port after a guest trap or Stop."""
        self.port_failed = True
        with Client(BIN, None, port=self.port) as client:
            self.port_failed = False
            try:
                info = client.request('INFO')
                directory = client.request('DIR').splitlines()[:-1]
                self.messages.put(('device', (info, directory)))
                yield client
            except (OSError, MonitorError):
                # MON1 closes on wire errors. Raw DBG1 bypasses that check.
                debug_error = self.action == 'debug' and not self.cancelled.is_set()
                self.port_failed = client.closed or debug_error
                raise

    def usb_run(self, image):
        """Run the verified image in RAM. Stream UTF-8 across READ boundaries."""
        decoder = codecs.getincrementaldecoder('utf-8')('replace')
        tail = bytearray()
        self.messages.put(('stage', 'Uploading to Pico 2 RAM on ' + self.port))
        with self.usb_client() as client:
            if self.cancelled.is_set():
                raise InterruptedError()
            client.upload(image, ram=True, cancelled=self.cancelled)
            client.request('RUN', '-')
            self.messages.put(('running', False))
            while True:
                status = client.request('STATUS')
                state, *fields = status.split()
                if self.cancelled.is_set():
                    if state in ('running', 'paused', 'breakpoint'):
                        client.request('STOP')
                    raise InterruptedError()
                data = client.read()
                tail.extend(data)
                del tail[:-131072]
                finished = state != 'running' and not data
                text = decoder.decode(data, final=finished)
                if text:
                    self.messages.put(('guest', text))
                if finished:
                    if state != 'halted' or 'dropped=0' not in fields:
                        raise MonitorError('Pico 2: ' + status)
                    result = next(field[7:] for field in fields if field.startswith('result='))
                    return int(result), decode(tail)
                if not data:
                    self.cancelled.wait(.01)

    def debug(self, command):
        flags = ['--files'] if self.files else []
        if not self.port:
            if self.interactive and not self.input_data and self.session.plan.desktop:
                flags.append('--studio-input')
            return self.debug_process([command[0], '--studio', *flags, *command[2:]])
        self.messages.put(('stage', 'Uploading to Pico 2 RAM on ' + self.port))
        with self.usb_client() as client:
            if self.cancelled.is_set():
                raise InterruptedError()
            client.begin_debug(command[-1], cancelled=self.cancelled)
            try:
                return self.debug_process([command[0], '--studio', '--studio-usb', command[-1]],
                                          client.usb)
            finally:
                client.usb.debug_write(b'Q')

    def debug_process(self, command, usb=None):
        """Service DBG1 records only during an explicitly selected USB job."""
        with subprocess.Popen(command, stdin=subprocess.PIPE,
                              cwd=self.session.path.parent if self.files else None,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
            self.child = child
            if self.cancelled.is_set():
                self.stop()
            reader = threading.Thread(target=self.guest_output, args=(child.stdout,))
            reader.start()
            for raw in child.stderr:
                line = decode(raw).rstrip('\r\n')
                if line.startswith('\x1e'):
                    key, _, value = line[1:].partition(' ')
                    if usb and key in ('usb-read', 'usb-write'):
                        try:
                            if key == 'usb-read':
                                child.stdin.write(usb.debug_read().hex().encode() + b'\n')
                                child.stdin.flush()
                            else:
                                usb.debug_write(bytes.fromhex(value))
                        except Exception:
                            child.kill()
                            reader.join()
                            raise
                    elif key == 'guest-input' and '--studio-input' in command:
                        self.messages.put(('running', True))
                        while not self.cancelled.is_set() and child.poll() is None:
                            try:
                                response = self.lines.get(timeout=.1)
                            except queue.Empty:
                                continue
                            try:
                                child.stdin.write(b':' + (response or b'').hex().encode() + b'\n')
                                child.stdin.flush()
                            except OSError:
                                pass
                            break
                    elif key == 'site':
                        pc, unit, row, path = value.split(' ', 3)
                        units = self.sites.setdefault((Path(path), int(row)), {})
                        units.setdefault(unit, pc)
                    else:
                        self.messages.put((key, value))
                else:
                    self.messages.put(('debug', line + '\n'))
            reader.join()
            return child.wait(), b''

    def work(self):
        try:
            status = self.session.execute(self.action, self.debug, self.run, self.input_data, self.arguments,
                                          usb_run=self.usb_run if self.port and self.action == 'run' else None,
                                          export=self.export)
        except Exception as error:
            status = 'Action failed: ' + str(error)
        self.messages.put(('done', 'Stopped' if self.cancelled.is_set() else status))
