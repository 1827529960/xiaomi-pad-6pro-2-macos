#!/usr/bin/env python3
"""Run the usb=4 log port on this computer: the controller core's own model test, then the session over the same model."""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

DEVICE = Path(__file__).resolve().parents[1]
CORE = DEVICE / 'drivers/QcomXnuUsbDebug'


def main():
    clang = shutil.which('clang')
    if not clang:
        sys.exit('clang not found')
    flags = [clang, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-I', str(CORE),
             '-fsanitize=address,undefined', '-fno-sanitize-recover=all']
    with tempfile.TemporaryDirectory() as folder:
        for test in (CORE / 'tests/test_dwc3.c', DEVICE / 'package/tests/usb_log_host.c'):
            program = Path(folder) / test.stem
            subprocess.run([*flags, str(test), str(CORE / 'usb/Dwc3.c'), '-o', str(program)], check=True)
            print(f'== {test.relative_to(DEVICE)}', flush=True)
            subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
