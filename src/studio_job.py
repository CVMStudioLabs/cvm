"""Process ownership and asynchronous debugger transport."""
import subprocess
import threading

from studio_session import decode


class Job:
    """One build and optional guest. Only the Tk thread touches widgets."""
    def __init__(self, session, action, messages, input_data):
        self.input_data = input_data
        self.session, self.action, self.messages = session, action, messages
        self.cancelled = threading.Event()
        self.child = None

    def stop(self):
        self.cancelled.set()
        if self.child and self.child.poll() is None:
            self.child.kill()

    def run(self, command, **kwargs):
        if self.cancelled.is_set():
            raise InterruptedError()
        if "--budget" not in command:
            with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE) as child:
                self.child = child
                if self.cancelled.is_set():
                    self.stop()
                out, err = child.communicate()
                if self.cancelled.is_set():
                    raise InterruptedError()
                return subprocess.CompletedProcess(command, child.returncode, out, err)
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE) as child:
            self.child = child
            if self.cancelled.is_set():
                self.stop()
            out, err = child.communicate(kwargs['input'])
            return subprocess.CompletedProcess(command, child.returncode, out, err)

    def guest_output(self, stream):
        while True:
            chunk = stream.read1(8192)
            if not chunk:
                return
            self.messages.put(('guest', decode(chunk)))

    def debug(self, command):
        with subprocess.Popen([command[0], '--studio', *command[2:]], stdin=subprocess.PIPE,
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
                    self.messages.put((key, value))
                else:
                    self.messages.put(('debug', line + '\n'))
            reader.join()
            return child.wait(), b''

    def work(self):
        try:
            status = self.session.execute(self.action, self.debug, self.run, self.input_data)
        except Exception as error:
            status = 'Action failed: ' + str(error)
        self.messages.put(('done', 'Stopped' if self.cancelled.is_set() else status))
