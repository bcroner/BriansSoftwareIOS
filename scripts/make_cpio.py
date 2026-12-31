#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Packs a directory as a gzipped "newc" cpio archive, the initramfs format.

Files are owned by root and carry no timestamps, so equal input gives a
byte-identical archive, and no root access is needed to build it.
"""
import gzip
import os
import stat
import sys


def record(ino, name, mode, nlink, data=b"", rdev=(0, 0)):
    raw = name.encode() + b"\0"
    fields = [ino, mode, 0, 0, nlink, 0, len(data), 0, 0, rdev[0], rdev[1], len(raw), 0]
    head = b"070701" + "".join(f"{v:08x}" for v in fields).encode() + raw
    head += b"\0" * (-len(head) % 4)
    return head + data + b"\0" * (-len(data) % 4)


def main(root, out):
    # The kernel opens /dev/console before init has mounted anything.
    nodes = [("dev/console", stat.S_IFCHR | 0o600, (5, 1)), ("dev/null", stat.S_IFCHR | 0o666, (1, 3))]
    entries = []
    for base, dirs, files in os.walk(root):
        dirs.sort()
        for name in dirs + sorted(files):
            full = os.path.join(base, name)
            entries.append((os.path.relpath(full, root), full))
    entries.sort()

    with open(out, "wb") as raw, gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as gz:
        ino = 1
        for rel, full in entries:
            st = os.lstat(full)
            if stat.S_ISDIR(st.st_mode):
                gz.write(record(ino, rel, stat.S_IFDIR | 0o755, 2))
            else:
                with open(full, "rb") as f:
                    data = f.read()
                gz.write(record(ino, rel, stat.S_IFREG | (0o755 if st.st_mode & 0o100 else 0o644), 1, data))
            ino += 1
        for name, mode, rdev in nodes:
            gz.write(record(ino, name, mode, 1, rdev=rdev))
            ino += 1
        gz.write(record(0, "TRAILER!!!", 0, 1))
    print(f"[make_cpio] {out}: {len(entries) + len(nodes)} entries, {os.path.getsize(out)} bytes")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: make_cpio.py <rootfs dir> <out.cpio.gz>")
    main(sys.argv[1], sys.argv[2])
