#!/usr/bin/env python3
"""Control a hosted or USB Pico 2 monitor through MON1."""
import argparse
from pathlib import Path
import sys
import time
from studio_monitor_client import Client, MonitorError


def run(client, name, timeout):
    client.request("RUN", name)
    deadline = time.monotonic() + timeout
    while True:
        status = client.request("STATUS")
        data = client.read()
        sys.stdout.buffer.write(data)
        sys.stdout.buffer.flush()
        if not status.startswith("running ") and not data:
            print(status, file=sys.stderr)
            return 0 if status.startswith("halted ") and "dropped=0 " in status else 1
        if time.monotonic() > deadline:
            raise MonitorError("Run timed out")
        if not data:
            time.sleep(.01)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group()
    target.add_argument("--flash", default="cvmmon.flash")
    target.add_argument("--port", help="Pico 2 USB CDC device or COM port")
    parser.add_argument("--ssd1306", choices=("0x3c", "0x3d"), default="0x3c",
                        help="simulated OLED address")
    parser.add_argument("--timeout", type=float, default=30, help="run limit in seconds")
    parser.add_argument("command", choices=("info", "devices", "scan", "mem", "list", "upload",
                        "try", "verify", "delete", "autorun", "run", "shell", "console"))
    parser.add_argument("args", nargs="*")
    options = parser.parse_args()
    cmd, args = options.command, options.args
    if cmd == "scan" and args:
        parser.error("scan takes no arguments")
    if cmd == "try" and (not options.port or len(args) != 1):
        parser.error("use --port DEVICE try FILE for RAM execution")
    if cmd == "upload" and len(args) not in (1, 2):
        parser.error("upload FILE [NAME]")
    if cmd in ("run", "console") and len(args) != 1:
        parser.error("run NAME")
    with Client(Path(__file__).parent, options.flash, oled=int(options.ssd1306, 16),
                port=options.port) as client:
        if cmd == "scan":
            print(client.scan())
            return 0
        if cmd == "try":
            return run(client, client.upload(args[0], ram=True), options.timeout)
        if cmd == "upload":
            print(client.upload(*args))
        elif cmd in ("run", "console"):
            return run(client, args[0], options.timeout)
        elif cmd == "shell":
            for line in sys.stdin:
                words = line.split()
                if not words:
                    continue
                if words[0].upper() == "QUIT":
                    break
                try:
                    if words[0].upper() == "CONSOLE":
                        sys.stdout.flush()
                        sys.stdout.buffer.write(client.read())
                        sys.stdout.buffer.flush()
                    else:
                        print(client.request(*words), flush=True)
                except MonitorError as exc:
                    if client.closed:
                        raise
                    print("ERR", exc, file=sys.stderr)
        else:
            print(client.request("DIR" if cmd == "list" else cmd, *args))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, MonitorError, KeyboardInterrupt) as error:
        sys.exit(str(error) or "Interrupted")
