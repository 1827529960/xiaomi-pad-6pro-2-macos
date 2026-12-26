#!/usr/bin/env python3
"""Host test of package/CrashReportText.h: what it takes from a crash report, and that no input makes it read outside the text."""
import json
import os
from pathlib import Path
import random
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "CrashReportText.h"
static void line(void *c, const char *part, const char *text, size_t n) {
    size_t *lines = c; ++*lines;
    if (!n || n > 150) abort();
    printf("%s: %.*s\n", part, (int)n, text);
}
int main(void) {   /* cases on standard input: a length line, then that many bytes; an exact heap copy lets the sanitizer see a wild read */
    size_t n, lines;
    while (scanf("%zu%*c", &n) == 1) {
        char *t = malloc(n ? n : 1); if (n && fread(t, 1, n, stdin) != n) return 2;
        lines = 0; crash_report_excerpt(t, n, line, &lines); printf("== %zu\n", lines); free(t);
    }
    return 0;
}
"""


def report(message, frames):
    head = {'app_name': 'Safari', 'timestamp': '2026-12-26 15:06:40.00 +0800', 'bundleID': 'com.apple.Safari'}
    body = {'uptime': 460, 'exception': {'codes': '0x0, 0x0', 'type': 'EXC_CRASH', 'signal': 'SIGABRT'},
            'termination': {'code': 6, 'namespace': 'SIGNAL', 'indicator': 'Abort trap: 6'},
            'asi': {'CoreFoundation': [message]}, 'faultingThread': 0}
    lines = ['  "%s" : %s' % (k, json.dumps(v, separators=(',', ':'))) for k, v in body.items()]
    thread = {'triggered': True, 'id': 5, 'threadState': {'x': [{'value': i} for i in range(29)]},
              'frames': [{'imageOffset': i, 'symbol': s, 'imageIndex': 1} for i, s in enumerate(frames)]}
    other = {'id': 6, 'frames': [{'imageOffset': 0, 'symbol': 'mach_msg2_trap', 'imageIndex': 1}]}
    lines.append('  "threads" : %s' % json.dumps([thread, other], separators=(',', ':')))
    return json.dumps(head) + '\n{\n' + ',\n'.join(lines) + '\n}\n'


def main():
    good = report("*** Terminating app: '-[X y]: unrecognized selector'", ['__pthread_kill', 'abort', 'objc_exception_throw'])
    rng = random.Random(8475)
    cases = [good, '', '\n', '"asi" :', good[:300]]
    for _ in range(3000):
        text = bytearray(good.encode())
        for _ in range(rng.randrange(1, 30)):
            text[rng.randrange(len(text))] = rng.randrange(1, 127)
        cases.append(bytes(text[:rng.randrange(len(text) + 1)]).decode())
    data = b''.join(str(len(c.encode())).encode() + b'\n' + c.encode() for c in cases)
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / 'main.c'
        source.write_text(MAIN)
        subprocess.run([os.environ.get('CC') or 'cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-g',
                        '-I', str(ROOT / 'package'), str(source), '-o', folder + '/t'], check=True)
        out = subprocess.run([folder + '/t'], input=data, stdout=subprocess.PIPE, check=True).stdout.decode()
    first = out.split('== ')[0]
    whole = ''.join(line.split(': ', 1)[1] for line in first.splitlines())   # long values continue on the next line
    for wanted in ('{"app_name": "Safari"', 'EXC_CRASH', 'Abort trap: 6', 'unrecognized selector', '__pthread_kill',
                   'objc_exception_throw'):
        assert wanted in whole, wanted
    assert '"value"' not in whole, 'registers left out'
    assert 'mach_msg2_trap' not in whole, 'the other threads left out'
    assert out.count('== ') == len(cases)
    print(f'crash report excerpt: PASS ({len(cases)} reports, {first.count(chr(10))} lines for a whole one)')


if __name__ == '__main__':
    main()
