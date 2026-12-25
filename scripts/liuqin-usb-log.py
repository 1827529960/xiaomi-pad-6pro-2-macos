#!/usr/bin/env python3
"""Save the kernel log that a start with usb=4 sends over the USB cable (package/UsbLog.c).

  liuqin-usb-log.py --output start.log              wait for the tablet and follow its log until interrupted
  liuqin-usb-log.py --output start.log --seconds 60 the same for a limited time
  liuqin-usb-log.py --fastboot                      restart the tablet into fastboot

Each time the port opens the tablet sends everything it still holds, so a log may repeat after a reconnection.
"""
import argparse
import fcntl
import glob
import os
import select
import struct
import sys
import termios
import time
import tty

PORTS = ('/dev/cu.usbmodemLIUQINLOG*', '/dev/serial/by-id/*LIUQINLOG*')
DTR = struct.pack('I', termios.TIOCM_DTR)


def open_port():
    """The port, opened raw with DTR on, or None while the tablet does not offer it."""
    for path in sorted(p for pattern in PORTS for p in glob.glob(pattern)):
        try:
            port = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        except OSError:
            continue
        try:
            tty.setraw(port)
            fcntl.ioctl(port, termios.TIOCMBIS, DTR)
        except (OSError, termios.error):
            os.close(port)
            continue
        print(f'-- {path} open', file=sys.stderr, flush=True)
        return port
    return None


def read_port(port, wait):
    """Bytes, b'' when there are none for now, or None once the port is gone."""
    try:
        if not select.select([port], [], [], wait)[0]:
            return b''
        return os.read(port, 65536) or None
    except BlockingIOError:
        return b''
    except OSError:
        return None


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--output', help='file the log is appended to')
    p.add_argument('--seconds', type=float, help='stop after this long')
    p.add_argument('--fastboot', action='store_true', help='ask the tablet to restart into fastboot, then stop')
    a = p.parse_args()
    if not a.output and not a.fastboot:
        p.error('give --output, --fastboot or both')
    end = time.monotonic() + (a.seconds or (15 if a.fastboot else float('inf')))
    out = open(a.output, 'ab', buffering=0) if a.output else None
    port, asked = None, False
    while time.monotonic() < end:
        if port is None:
            port = open_port()
            if port is None:
                time.sleep(0.2)
                continue
        if a.fastboot and not asked:
            os.write(port, b'\nfastboot\n')
            asked = True
        data = read_port(port, 0.2)
        if data is None:
            os.close(port)
            port = None
            print('-- port gone', file=sys.stderr, flush=True)
            if asked:
                return 0
            continue
        if out:
            out.write(data)
        elif b'[usb log]' in data:
            sys.stdout.write(data[data.rindex(b'[usb log]'):].decode('utf-8', 'replace'))
    return 1 if a.fastboot else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(0)
