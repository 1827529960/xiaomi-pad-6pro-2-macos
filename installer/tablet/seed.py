# SPDX-License-Identifier: BSD-2-Clause-Patent
"""The seed of the data disk: what a new macOS data volume holds before its first start. The installer carries one small seed and, for each size,
the few pages that differ in it (scripts/make-installer-seed.py)."""
import hashlib
import json
import struct

from disk import need

PAGE = 4096


def pages_of(blob):
    """(bytes of the disk, {page number: page}) of a packed seed (DBRDISK1)."""
    magic, version, page, size, count = struct.unpack_from('<8sIIQQ', blob)
    need(magic == b'DBRDISK1' and version == 1 and page == PAGE and count <= 65536, 'not a data seed')
    pages, at, end = {}, 32 + 16 * count, 0
    for index in range(count):
        offset, length = struct.unpack_from('<QQ', blob, 32 + 16 * index)
        need(length and not (offset | length) % PAGE and end <= offset <= size - length and at + length <= len(blob), 'the data seed is damaged')
        for step in range(0, length, PAGE):
            data = bytes(blob[at + step:at + step + PAGE])
            if any(data):
                pages[(offset + step) // PAGE] = data
        at, end = at + length, offset + length
    need(at == len(blob), 'the data seed is damaged')
    return size, pages


def pack(size, pages):
    runs = []
    for number in sorted(pages):
        if runs and runs[-1][0] + runs[-1][1] == number:
            runs[-1][1] += 1
        else:
            runs.append([number, 1])
    return struct.pack('<8sIIQQ', b'DBRDISK1', 1, PAGE, size, len(runs)) + b''.join(struct.pack('<QQ', a * PAGE, n * PAGE) for a, n in runs) + \
        b''.join(pages[number] for number in sorted(pages))


def identity(size, pages):
    """As the kernel computes it for a disk above 2 GiB (drivers/RamBlock/SeedDisk.h)."""
    digest = hashlib.sha256(b'SHNGSEED2' + struct.pack('<Q', size))
    for number in sorted(pages):
        digest.update(struct.pack('<Q', number) + pages[number])
    return digest.hexdigest()


def for_size(folder, most):
    """The seed with the largest known size of at most MOST GiB: (its bytes, size of the disk, identity)."""
    small = (folder / 'seed.dbr').read_bytes()
    known = json.loads((folder / 'sizes.json').read_text())
    need(hashlib.sha256(small).hexdigest() == known['seed'], 'the data seed is damaged')
    fitting = [int(gib) for gib in known['sizes'] if int(gib) <= most]
    need(fitting, 'there is too little room for the data of macOS')
    entry, blob = known['sizes'][str(max(fitting))], (folder / 'sizes.bin').read_bytes()
    _, pages = pages_of(small)
    for number, index in entry['pages']:
        pages[number] = blob[index * PAGE:index * PAGE + PAGE]
    for number in entry['gone']:
        pages.pop(number, None)
    need(identity(entry['bytes'], pages) == entry['identity'], 'the data seed of this size is damaged')
    return pack(entry['bytes'], pages), entry['bytes'], entry['identity']
