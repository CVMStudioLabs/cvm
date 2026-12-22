"""Offline USB discovery and cancellation tests. Never open a real port."""
from pathlib import Path
import plistlib
from queue import Queue
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
import studio_ports
from studio_job import Job
from studio_monitor_client import MonitorError

case = sys.argv[2]
if case == 'linux':
    with tempfile.TemporaryDirectory() as root:
        for index, product in enumerate(('0009', '000f', '0009')):
            tty = Path(root) / ('ttyACM%d' % index)
            (tty / 'device').mkdir(parents=True)
            (tty / 'idVendor').write_text('2e8a' if index < 2 else '1234')
            (tty / 'idProduct').write_text(product)
        (Path(root) / 'ttyACM0' / 'serial').write_text('board-A\n')
        assert dict(studio_ports.linux_ports(Path(root))) == {'/dev/ttyACM0': 'board-A'}
elif case == 'mac':
    nodes = [{'idVendor': 0x2e8a, 'idProduct': 9, 'USB Serial Number': 'board-B', 'IORegistryEntryChildren': [
        {'IOCalloutDevice': '/dev/cu.usbmodem1'},
        {'idVendor': 123, 'idProduct': 9, 'USB Serial Number': 'board-B', 'IORegistryEntryChildren': [
            {'IOCalloutDevice': '/dev/cu.usbmodem2'}]}]}]
    with patch('studio_ports.sys.platform', 'darwin'), \
         patch('studio_ports.subprocess.check_output', return_value=plistlib.dumps(nodes)):
        assert studio_ports.candidates() == {'/dev/cu.usbmodem1': 'board-B'}
elif case == 'windows':
    matches = [SimpleNamespace(device='COM3', vid=0x2e8a, pid=9, serial_number='board-C'),
               SimpleNamespace(device='COM7', vid=None, pid=None)]
    with patch('studio_ports.sys.platform', 'win32'), \
         patch.dict(sys.modules, {'serial.tools.list_ports': SimpleNamespace(comports=lambda: matches)}):
        assert studio_ports.candidates() == {'COM3': 'board-C'}
elif case in ('cancel', 'trap', 'stream'):
    job = Job(None, 'run', Queue(), b'')
    job.port = 'fixture'
    with patch('studio_job.Client') as client:
        peer = client.return_value.__enter__.return_value
        if case == 'cancel':
            def request(verb, *args):
                if verb == 'INFO':
                    return 'CVM test pico2 Cortex-M33 MON1 DBG1'
                if verb == 'DIR':
                    return 'END'
                if verb == 'STATUS':
                    job.cancelled.set()
                    return 'running app=-'
            peer.request.side_effect = request
            try:
                job.usb_run(None)
            except InterruptedError:
                assert peer.request.call_args.args == ('STOP',)
                assert ('device', ('CVM test pico2 Cortex-M33 MON1 DBG1', [])) in list(job.messages.queue)
            else:
                raise AssertionError('cancellation ignored')
        elif case == 'trap':
            peer.request.return_value = 'trapped app=- result=0 dropped=0 fault'
            peer.read.return_value = b''
            try:
                job.usb_run(None)
            except MonitorError as exc:
                assert 'fault' in str(exc)
            else:
                raise AssertionError('trap treated as success')
        else:
            peer.request.return_value = 'halted app=- result=42 dropped=0'
            peer.read.side_effect = [b'\xc3', b'\xa9', b'']
            assert job.usb_run(None) == (42, 'é')
            assert ('guest', 'é') in list(job.messages.queue)
else:
    raise AssertionError(case)
