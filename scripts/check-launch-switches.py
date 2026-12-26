#!/usr/bin/env python3
"""Host checks of package/LaunchSwitches.h: when the start-up policy leaves launchd's disabled.plist, with the owner's choices, alone."""
import os
import plistlib
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include <stdio.h>
#include <stdlib.h>
#include "LaunchSwitches.h"
int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb");
    if (argc != 3 || !f) return 2;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    rewind(f);
    char *text = malloc(size ? size : 1);   /* exactly as long as the file: a read past it is caught */
    if (fread(text, 1, size, f) != (size_t)size) return 2;
    printf("%d", launch_switches_kept(text, size, argv[2]));
    free(text);
    fclose(f);
    return 0;
}
"""
HEAD = '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict>'
WANT = HEAD + '<key>com.apple.watchdogd</key><true/><key>com.apple.ReportMemoryException</key><true/></dict></plist>\n'
OURS = {'com.apple.watchdogd': True, 'com.apple.ReportMemoryException': True}


def xml(switches):
    return plistlib.dumps(switches)


CASES = [
    ('the file of the first start', WANT.encode(), 1),
    ('launchd wrote it anew', xml(OURS), 1),
    ('Remote Login on', xml({**OURS, 'com.openssh.sshd': False}), 1),
    ('others before and after', xml({'a.b': True, **OURS, 'z.y': False}), 1),
    ('a switch is missing', xml({'com.apple.watchdogd': True, 'com.openssh.sshd': False}), 0),
    ('a switch is the other way', xml({**OURS, 'com.apple.watchdogd': False}), 0),
    ('a longer label only', xml({'com.apple.watchdogd.old': True, 'com.apple.ReportMemoryException': True}), 0),
    ('no file', b'', 0),
    ('cut off', xml(OURS)[:-20], 0),
    ('cut off in a value', xml(OURS).split(b'<true/>')[0] + b'<tr', 0),
    ('binary', plistlib.dumps(OURS, fmt=plistlib.FMT_BINARY), 0),
]
with tempfile.TemporaryDirectory() as folder:
    source, binary, sample = Path(folder, 'main.c'), Path(folder, 't'), Path(folder, 'disabled.plist')
    source.write_text(MAIN)
    subprocess.run([os.environ.get('CC') or 'cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I',
                    str(ROOT / 'package'), str(source), '-o', str(binary)], check=True)
    for name, text, kept in CASES:
        sample.write_bytes(text)
        out = subprocess.run([str(binary), str(sample), WANT], check=True, capture_output=True, text=True).stdout
        if out != str(kept):
            raise SystemExit(f'FAIL: {name}: {out}, expected {kept}')
print(f'launch switches: PASS ({len(CASES)} checks)')
