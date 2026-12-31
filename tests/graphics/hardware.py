"""Opt-in Pico 2 OLED acceptance. Run verified images in RAM only."""
import argparse
import json
import os
from pathlib import Path
import queue
import sys
import tempfile

BIN = Path(__file__).resolve().parents[2]/'bin'
sys.path.insert(0, str(BIN))
from studio_job import Job
from studio_monitor_client import Client
from studio_session import Session, create


def directory(port):
    with Client(BIN, None, port=port) as client:
        if client.request('INFO').split()[2:3] != ['pico2']:
            raise RuntimeError('Expected a Pico 2 monitor')
        if client.request('STATUS').split()[0] in ('running', 'paused', 'breakpoint'):
            raise RuntimeError('Stop the current guest before testing')
        return client.request('DIR')


def accept(port, address, folder):
    before = directory(port)
    try:
        for stem in ('bars', 'gauge', 'dashboard'):
            for name in (stem, 'basic-' + stem):
                path = create(name, folder/name)
                project = json.loads(path.read_text())
                project['oled_address'] = address
                path.write_text(json.dumps(project))
                session = Session(path)
                session.configure('Debug', 'sim-pico2', usb=True)
                job = Job(session, 'run', queue.Queue(), b'')
                job.port = port
                result = session.execute('run', usb_run=job.usb_run)
                if result != 'Guest exit 0' or session.console:
                    raise RuntimeError((name, result, session.build, session.console))
                print(name, 'RAM run passed', flush=True)
    finally:
        if directory(port) != before:
            raise RuntimeError('Application directory changed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--physical', required=True, help='idle Pico 2 serial port')
    parser.add_argument('--address', type=lambda s: int(s, 0), choices=(60, 61), required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        os.environ.update(HOME=tmp, XDG_CONFIG_HOME=tmp, APPDATA=tmp, USERPROFILE=tmp)
        accept(args.physical, args.address, Path(tmp))
