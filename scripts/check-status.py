#!/usr/bin/env python3
"""Host checks of the menu bar app's readings: package/LiuqinStatus.h, and that status/profile.json5 names only what a driver publishes."""
import os
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include <stdio.h>
#include "LiuqinStatus.h"
static int failed, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; printf("FAIL: line %d: %s\n", __LINE__, #x); } } while (0)
int main(void) {
    /* start 11, music playing: 4.8 V x 1.6 A in, 383 mA out of the battery at 4.172 V */
    struct lq_power p = lq_power_flow(1, 4800, 1603, 4172, -383);
    CHECK(p.in_mw == 7694 && p.battery_mw == -1597 && p.load_mw == 9291);
    p = lq_power_flow(1, 9000, 3000, 4300, 5000);   /* charging: what does not go into the cells runs the tablet */
    CHECK(p.in_mw == 27000 && p.battery_mw == 21500 && p.load_mw == 5500);
    p = lq_power_flow(0, 4800, 1603, 4000, -1000);  /* unplugged: a stale reading of the port counts for nothing */
    CHECK(p.in_mw == 0 && p.battery_mw == -4000 && p.load_mw == 4000);
    p = lq_power_flow(1, 0, 0, 4000, 500);          /* charging, port not read: no load rather than a negative one */
    CHECK(p.in_mw == 0 && p.load_mw == 0);
    CHECK(lq_power_flow(1, 20000, 6000, 4400, 12000).in_mw == 120000);

    CHECK(lq_mean_mhz(0, 3187ull * 1000000000, 0, 1000000000) == 3187);
    CHECK(lq_mean_mhz(5, 5 + 300ull * 500000000 + 1300ull * 500000000, 7, 1000000007) == 800);
    CHECK(lq_mean_mhz(10, 10, 20, 20) == 0);        /* two looks within one window */
    CHECK(lq_mean_mhz(10, 5, 20, 30) == 0);

    CHECK(lq_restart_target("fastboot") == 1 && lq_restart_target("none") == 0);
    CHECK(lq_restart_target("android") == -1 && lq_restart_target("") == -1 && lq_restart_target(0) == -1);
    CHECK(lq_restart_target("fastboot2") == -1 && lq_restart_target("fast") == -1);
    if (!failed) printf("%d", checks);
    return failed != 0;
}
"""
# Where each class of the profile is, and how its keys look in the source.
SOURCES = {'LiuqinStatus': 'package/LiuqinStatus.cpp', 'ShengBacklight': 'package/AppleARMBacklight.cpp',
           'ShengWifiInterface': None}

with tempfile.TemporaryDirectory() as folder:
    source, binary = Path(folder, 'main.c'), Path(folder, 't')
    source.write_text(MAIN)
    subprocess.run([os.environ.get('CC') or 'cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I',
                    str(ROOT / 'package'), str(source), '-o', str(binary)], check=True)
    done = subprocess.run([str(binary)], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stdout)
    checks = int(done.stdout)

profile = (ROOT / 'status/profile.json5').read_text()
named = re.findall(r'\{ iokit: "(\w+)", key: "([^"]+)"', profile)
named += [('LiuqinStatus', re.search(rf'\b{k}: "([^"]+)"', profile)[1]) for k in ('request', 'pending')]
for name, key in named:
    text = (ROOT / SOURCES[name]).read_text()
    if not re.search(rf'class {name} : public IOService', text):
        raise SystemExit(f'FAIL: no class {name} in {SOURCES[name]}')
    for part in key.replace('{i}', '%u').split('/'):
        if f'"{part}"' not in text:
            raise SystemExit(f'FAIL: {SOURCES[name]} does not publish {key}')
        checks += 1
# The GPU's load is a number in a line of a text: the expression must find it in the line the driver's format makes.
name, match = re.search(r'gpu_load: \{ sysctl: "([\w.]+)", match: "(.+?)" \}', profile).groups()
diag = (ROOT / 'package/BootDiagExport.c').read_text()
line = re.search(r'"(\[gpu dcvs\][^"]*)\\n"', diag)[1]
found = re.search(match.replace('\\\\', '\\'), re.sub('%u', lambda _, n=iter(range(11, 99)): str(next(n)), line).replace('%%', '%'))
if name.split('.')[1] not in diag or not found or found[1] != '14':   # the fourth number of the line
    raise SystemExit(f'FAIL: gpu_load does not read the busy figure of {line}')
checks += 1
if not any('ShengWifiInterface' in p.read_text() for p in (ROOT / 'package').glob('*.cpp')):
    raise SystemExit('FAIL: no class ShengWifiInterface')
print(f'status readings: PASS ({checks} checks)')
