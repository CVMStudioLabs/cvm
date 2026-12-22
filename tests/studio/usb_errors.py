"""Exercise serial diagnostics without opening any user devices."""
import errno
import os
import sys
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, sys.argv[1])
from studio_monitor_client import Client, MonitorError

case = sys.argv[2]
port = 'fixture-port'


def expect(message):
    try:
        Client('.', None, port=port)
    except MonitorError as error:
        assert port in str(error) and message in str(error), str(error)
    else:
        raise AssertionError('unexpected connection')


if case in ('stale', 'missing_group', 'active'):
    # The account database can change without affecting a running Studio.
    group = SimpleNamespace(getgrgid=lambda gid: SimpleNamespace(gr_name='dialout'))
    user = SimpleNamespace(getpwuid=lambda uid: SimpleNamespace(pw_name='test', pw_gid=10))
    account = [10] if case == 'missing_group' else [10, 20]
    process = [10, 20] if case == 'active' else [10]
    expected = {'missing_group': 'missing dialout membership',
                'stale': 'Log out of the Linux desktop', 'active': 'already active'}
    with patch.dict(sys.modules, grp=group, pwd=user), \
         patch('sys.platform', 'linux'), \
         patch('studio_monitor_client.os', stat=lambda path: SimpleNamespace(st_gid=20),
               getuid=lambda: 1000, getegid=lambda: 10, getgroups=lambda: process,
               getgrouplist=lambda name, gid: account), \
         patch('studio_monitor_client.UsbPort', side_effect=PermissionError(errno.EACCES, 'denied')):
        expect(expected[case])
elif case in ('busy', 'absent', 'windows_access'):
    code, message = {'busy': (errno.EBUSY, 'Port busy'),
                     'absent': (errno.ENOENT, 'Port not found'),
                     'windows_access': (errno.EACCES, 'Device Manager')}[case]
    exc = OSError(code, 'test')
    if case == 'windows_access':
        wrapper = OSError('could not open COM port')
        wrapper.__context__ = exc
        exc = wrapper
    with patch('sys.platform', 'win32'), patch('studio_monitor_client.UsbPort', side_effect=exc):
        expect(message)
elif case == 'lock':
    import pty
    master, slave = pty.openpty()
    port = os.ttyname(slave)
    try:
        from studio_monitor_client import UsbPort
        first = UsbPort(port, 1)
        try:
            expect('Port busy')
        finally:
            first.close()
    finally:
        os.close(master)
        os.close(slave)
else:
    ready = b'MON1 READY\n'
    wrong = b'MON1:1 OK ' + b'CVM hosted MON1'.hex().encode() + b'\n'
    replies, message = {
        'timeout': ([TimeoutError()], 'timed out'),
        'disconnect': ([ready, OSError(errno.EIO, 'lost')], 'USB connection lost'),
        'wrong_monitor': ([b'Other application\n'], 'Unexpected reply'),
        'wrong_board': ([ready, wrong], 'Incompatible firmware'),
        'invalid': ([ready, b'invalid\n'], 'Invalid MON1 reply')
    }[case]
    with patch('studio_monitor_client.UsbPort') as device:
        device.return_value.exchange.side_effect = replies
        expect(message)
        device.return_value.close.assert_called()
