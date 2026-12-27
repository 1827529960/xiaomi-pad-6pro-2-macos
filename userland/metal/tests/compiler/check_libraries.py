#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Compile every function of Metal libraries for the tablet's GPU: which ones come out, and why the others do not.

  check_libraries.py WORK FILE_OR_DIRECTORY... [--jobs N] [--reasons N]

WORK is where scripts/build-turnip-metal.py built, on the same Mac. The compiler is built once more for the Mac itself, with Mesa's
assertions on, and called through the functions Metal's compiler service calls. Directories are searched for .metallib files. That service
changes a function before: it puts in the function constants, and numbers what connects a fragment function to its vertex function. Here the
numbers are the places in the function's own list, and a function whose constants matter is refused."""
import argparse
from collections import Counter, deque
import ctypes as c
import json
import multiprocessing
from pathlib import Path
import runpy
import shutil
import struct
import sys
import threading
import time

HERE = Path(__file__).resolve().parent
METAL = HERE.parents[1]
ENDED = 'the compiler ended or took a minute'
STAGES = (0, 1, 2)                                     # vertex, fragment and kernel, in a library as in shader::Stage
AIR = 0x01000017                                       # the CPU type of the slice other GPUs' drivers compile


def slices(data):
    """The libraries of a file: one, or those in AIR among the ones for Apple's GPUs."""
    if data[:4] == b'MTLB':
        yield data
    elif data[:4] == bytes.fromhex('cafebabe'):
        for i in range(struct.unpack_from('>I', data, 4)[0]):
            cpu, _, offset, size, _ = struct.unpack_from('>5I', data, 8 + 20 * i)
            if cpu == AIR:
                yield data[offset:offset + size]


def functions(library):
    """(name, type, bitcode) of a library."""
    listed, = struct.unpack_from('<Q', library, 24)
    codes, = struct.unpack_from('<Q', library, 72)
    count, = struct.unpack_from('<I', library, listed)
    at = listed + 4
    for _ in range(count):
        size, = struct.unpack_from('<I', library, at)
        tag, entry = at + 4, {}
        while library[tag:tag + 4] != b'ENDT':
            length, = struct.unpack_from('<H', library, tag + 4)
            entry[library[tag:tag + 4]] = library[tag + 6:tag + 6 + length]
            tag += 6 + length
        at += size
        offset = codes + struct.unpack('<3Q', entry[b'OFFT'])[2]
        yield entry[b'NAME'].rstrip(b'\0').decode(), entry[b'TYPE'][0], library[offset:offset + struct.unpack('<Q', entry[b'MDSZ'])[0]]


def build(work, jobs):
    script = runpy.run_path(str(METAL.parents[1] / 'scripts/build-turnip-metal.py'))
    backend = runpy.run_path(str(METAL / 'build/backend.py'))
    backend['prepare'](work / 'mesa-store', work / 'mesa')
    mesa = backend['Build'](work / 'mesa', work / 'build-host-compiler', ['freedreno-kmds=wsl', 'buildtype=debugoptimized'], jobs=str(jobs))
    mesa.archive(work / 'host-compiler/libturnip.a', vulkan=False)
    # Meson names the SDK's own headers for zlib, before libc++'s.
    (work / 'host-compiler/flags').write_text(''.join(f + '\n' for f in mesa.flags().split('\n') if f and not f.endswith('/usr/include')))
    here = work / 'host-tests'
    here.mkdir(exist_ok=True)
    sdk = script['output_of']('xcrun', '--sdk', 'macosx', '--show-sdk-path')
    # The numbers the service would have put in.
    shutil.rmtree(here / 'compiler', ignore_errors=True)
    shutil.copytree(METAL / 'compiler', here / 'compiler')
    shutil.copyfile(METAL / 'shader_abi.h', here / 'shader_abi.h')
    source, line = here / 'compiler/stage_io.cpp', '        auto slot = varying(input);'
    text = source.read_text()
    if text.count(line) != 1:
        sys.exit('stage_io.cpp has another way to find a fragment input')
    source.write_text(text.replace(line, '        std::optional<int64_t> slot = input.argument->getArgNo(); //'))
    script['build_compiler'].__globals__['METAL'] = here
    return script['build_compiler'](here, work / 'host-compiler', work / 'llvm', ['-target', 'arm64-apple-macos15.0', '-isysroot', sdk], jobs)


def compiler(library, chip, work):
    """A process of its own: answers each (type, bitcode) with the size of the reply, or the sentence of the refusal."""
    lib = c.CDLL(str(library))
    lib.MTLCompilerCreate.restype = c.c_void_p
    compiled, release = lib.MTLCompilerBuildRequestWithSerializedBitcode, lib.MTLCompilerReleaseReply
    release.argtypes = [c.c_void_p]
    pointer, size = c.POINTER(c.c_void_p), c.POINTER(c.c_size_t)
    compiled.argtypes = [c.c_void_p, c.c_char_p, c.c_size_t, c.c_uint32, c.c_char_p, c.c_size_t, pointer, size, pointer, size, pointer, size, c.POINTER(c.c_char_p)]
    number = c.c_uint32(chip)
    plugin = lib.MTLCompilerCreate(c.byref(number), 4)
    while True:
        kind, code = work.recv()
        key = struct.pack('<4B4B3HHQ32I', kind, kind == 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, *[0] * 32)
        reply, error, sizes = [c.c_void_p() for _ in range(3)], c.c_char_p(), [c.c_size_t() for _ in range(3)]
        failed = compiled(plugin, key, len(key), 0, code, len(code), reply[0], sizes[0], reply[1], sizes[1], reply[2], sizes[2], error)
        work.send(error.value.decode(errors='replace') if failed else sizes[0].value)
        release(plugin)


def run(library, chip, queue, results):
    """Takes functions from the queue until it is empty. One that ends the compiler, or takes a minute, costs only its process."""
    context, process = multiprocessing.get_context('spawn'), None
    while True:
        try:
            path, name, kind, code = queue.popleft()
        except IndexError:
            break
        if not process:
            ours, theirs = context.Pipe()
            process = context.Process(target=compiler, args=(library, chip, theirs), daemon=True)
            process.start()
            theirs.close()
        began = time.monotonic()
        try:
            ours.send((kind, code))
            result = ours.recv() if ours.poll(60) else ENDED
        except (EOFError, OSError):
            result = ENDED
        results.append((path, name, kind, result, time.monotonic() - began))
        if result is ENDED:
            process.kill()
            process = None
    if process:
        process.kill()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('work', type=Path)
    parser.add_argument('libraries', type=Path, nargs='+')
    parser.add_argument('--jobs', type=int, default=8)
    parser.add_argument('--reasons', type=int, default=40)
    parser.add_argument('--report', type=Path, help='writes every result as JSON')
    arguments = parser.parse_args()
    library = build(arguments.work.resolve(), arguments.jobs)
    chip = int(next(line for line in (METAL / 'shader_abi.h').read_text().splitlines() if 'chipID =' in line).split('=')[1].split(';')[0], 0)
    files = [f for root in arguments.libraries for f in ([root] if root.is_file() else sorted(root.rglob('*.metallib')))]
    work, others, seen, unread = [], 0, set(), []
    for file in files:
        try:
            for part in slices(file.read_bytes()):
                for name, kind, code in functions(part):
                    if kind not in STAGES:
                        others += 1
                    elif (kind, code) not in seen:
                        seen.add((kind, code))
                        work.append((str(file), name, kind, code))
        except (OSError, struct.error, KeyError) as problem:
            unread.append((str(file), str(problem)))
    print(f'{len(files)} libraries, {len(work)} functions, {others} that are no entry points, {len(unread)} files not read', flush=True)
    results, queue = [], deque(work)
    threads = [threading.Thread(target=run, args=(library, chip, queue, results)) for _ in range(arguments.jobs)]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    good = [r for r in results if isinstance(r[3], int)]
    reasons = Counter(r[3] for r in results if not isinstance(r[3], int))
    print(f'{len(good)} compiled, {len(results) - len(good)} refused; longest {max((r[4] for r in results), default=0):.1f} s')
    for reason, count in reasons.most_common(arguments.reasons):
        named = [f'{Path(r[0]).name}: {r[1]}' for r in results if r[3] == reason]
        print(f'{count:6} {reason[:150]}   ({"; ".join(named[:40 if reason == ENDED else 1])})')
    if arguments.report:
        arguments.report.write_text(json.dumps(results))
    return 1 if ENDED in reasons or not good else 0


if __name__ == '__main__':
    sys.exit(main())
