#!/usr/bin/env python3
"""Host checks of the nits/level mapping in package/AppleARMBacklight.cpp, for both mappings the backlight chip has."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'package/AppleARMBacklight.cpp').read_text()


def function(name):
    start = source.index('    static uint32_t ' + name + '(')
    opening = source.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


start = source.index('#if defined(XNU_TARGET_OS_OSX) && XNU_TARGET_OS_OSX\nconstexpr uint32_t kMinNits')
constants = source[start:source.index('\nconstexpr uint32_t kStepMs', start)]
program = r'''
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
constexpr uint32_t kLinearFloor = 8;
static volatile uint32_t gLinearMap;
''' + constants + '\n' + function('milliNitsForLevel') + '\n' + function('levelForNits') + r'''
static unsigned checks;
static void check(bool ok, const char *what) {++checks; if (!ok) {fprintf(stderr, "FAIL (map %u): %s\n", gLinearMap, what); exit(1);}}
int main() {
#if XNU_TARGET_OS_OSX
    static const uint32_t levels[17] = {100, 222, 343, 465, 587, 708, 830, 952, 1074, 1195, 1317, 1439, 1560, 1682, 1804, 1925, 2047};
    for (unsigned i = 0; i < 17; ++i) check(levelForNits(kMacMarketingTable[i]) == levels[i], "slider steps are evenly spaced levels");
    for (gLinearMap = 0; gLinearMap < 2; gLinearMap = gLinearMap + 1) {
        const uint32_t floor = gLinearMap ? kLinearFloor : kMinLevel;
        check(levelForNits(INT32_MIN) == 0 && levelForNits(0) == 0 && milliNitsForLevel(0) == 0, "zero and below are dark");
        check(levelForNits(1) == floor && levelForNits(kMacMarketingTable[0]) == floor, "the lowest slider step stays readable");
        check(levelForNits(500 << 16) == kMaxLevel && levelForNits(INT32_MAX) == kMaxLevel, "the top is the top level");
        uint32_t last = 0, lastMilli = 0;
        for (int32_t fixed = 1; fixed > 0 && fixed <= (501 << 16); fixed += 211) {
            const uint32_t level = levelForNits(fixed);
            check(level >= last && level >= floor && level <= kMaxLevel, "levels rise with the nits and stay in range");
            last = level;
        }
        for (uint32_t level = 1; level <= kMaxLevel; ++level) {
            const uint32_t milli = milliNitsForLevel(level);
            check(milli >= lastMilli && milli >= kMinMilliNits && milli <= kMaxNits * 1000, "nits rise with the level and stay in range");
            if (level > floor && milli > kMinMilliNits + 1) {
                const int32_t fixed = (int32_t)(((uint64_t)milli << 16) / 1000 + 1);
                const uint32_t back = levelForNits(fixed);
                check(back + 1 >= level && back <= level + 1, "a level's nits lead back to it");
            }
            lastMilli = milli;
        }
    }
#else
    check(levelForNits(0) == 0 && levelForNits(1) == 1 && levelForNits(500 << 16) == kMaxLevel, "iPadOS mapping is proportional");
#endif
    printf("PASS backlight curve (%s): %u checks\n", XNU_TARGET_OS_OSX ? "macOS" : "iPadOS", checks);
}
'''
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    (path / 'curve.cpp').write_text(program)
    for macos in (1, 0):
        subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-Wno-unused-const-variable',
                        f'-DXNU_TARGET_OS_OSX={macos}', str(path / 'curve.cpp'), '-o', str(path / 'curve')], check=True)
        subprocess.run([str(path / 'curve')], check=True)
