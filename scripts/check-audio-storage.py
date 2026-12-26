#!/usr/bin/env python3
"""On a Mac: hal/ShengAudioPlugIn.c keeps the output volume over a restart, against a host that stands in for the audio server."""
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAIN = r"""
#include "ShengAudioPlugIn.c"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
static CFPropertyListRef kept;
static atomic_int writes, reads;
static OSStatus copyStored(AudioServerPlugInHostRef h, CFStringRef key, CFPropertyListRef *out) {
    (void)h; ++reads;
    assert(CFEqual(key, CFSTR("volume")));
    *out = kept ? CFRetain(kept) : NULL;
    return kept ? 0 : kAudioHardwareUnknownPropertyError;
}
static OSStatus writeStored(AudioServerPlugInHostRef h, CFStringRef key, CFPropertyListRef data) {
    (void)h;
    assert(CFEqual(key, CFSTR("volume")));
    if (kept) CFRelease(kept);
    kept = CFRetain(data);
    ++writes;
    return 0;
}
static OSStatus changed(AudioServerPlugInHostRef h, AudioObjectID o, UInt32 n, const AudioObjectPropertyAddress *a) {
    (void)h; (void)o; (void)n; (void)a; return 0;
}
static const AudioObjectPropertyAddress at = {kAudioLevelControlPropertyScalarValue, kAudioObjectPropertyScopeGlobal, 0};
static Float32 volume(void) {
    Float32 v = -1; UInt32 size = 0;
    assert(!GetPropertyData(NULL, kVolume, 0, &at, 0, NULL, sizeof v, &size, &v) && size == sizeof v);
    return v;
}
static void set(Float32 v) {assert(!SetPropertyData(NULL, kVolume, 0, &at, 0, NULL, sizeof v, &v));}
int main(void) {
    AudioServerPlugInHostInterface host = {.PropertiesChanged = changed, .CopyFromStorage = copyStored, .WriteToStorage = writeStored};
    assert(!Initialize(NULL, &host) && reads == 1 && volume() == 0.5f);         // the first start of all: not the loudest
    for (int i = 0; i <= 13; ++i) {set((Float32)i / 100); usleep(5000);}        // a drag of the slider
    assert(writes == 0);
    usleep(1500000);
    assert(writes == 1);
    gVolume = 0.5f;                                                            // a restart
    assert(!Initialize(NULL, &host) && fabsf(volume() - 0.13f) < 1e-6f);
    set(0); usleep(1500000);                                                   // silent stays silent
    gVolume = 0.5f;
    assert(!Initialize(NULL, &host) && volume() == 0 && writes == 2);
    const Float32 wrong = 7;
    CFRelease(kept); kept = CFNumberCreate(NULL, kCFNumberFloat32Type, &wrong); gVolume = 0.5f;
    assert(!Initialize(NULL, &host) && volume() == 0.5f);
    CFRelease(kept); kept = CFSTR("x"); gVolume = 0.5f;
    assert(!Initialize(NULL, &host) && volume() == 0.5f);
    puts("audio storage: PASS (writes 2, reads 5)");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as folder:
    source, binary = Path(folder, 'main.c'), Path(folder, 't')
    source.write_text(MAIN)
    subprocess.run(['xcrun', 'clang', '-Wall', '-Wextra', '-Werror', '-Wno-newline-eof', '-I', str(ROOT / 'hal'), '-I', str(ROOT / 'package'),
                    '-framework', 'CoreFoundation', '-framework', 'IOKit', '-framework', 'CoreAudio', str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
