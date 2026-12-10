#!/usr/bin/env python3
"""把 fw-audio/ 里的固件打成一个包，供 loader 放进内存、内核按名字取。

格式（小端）：
  0x00  magic  "ADSPFW01"
  0x08  u32 count
  0x0c  u32 reserved
  0x10  count × { char name[16]; u32 offset; u32 size; }   (24 字节)
  ...   数据（每个文件 16 字节对齐）
"""
import os
import struct
import sys

HEADER = 16
ENTRY = 24


def main():
    if len(sys.argv) < 3:
        print("usage: mk-fwpack.py <fw-dir> <out.pack> [prefix]", file=sys.stderr)
        return 1
    src, out = sys.argv[1], sys.argv[2]
    prefix = sys.argv[3] if len(sys.argv) > 3 else ""
    names = sorted(n for n in os.listdir(src)
                   if os.path.isfile(os.path.join(src, n)) and (not prefix or n.startswith(prefix)))
    if not names:
        print("no files in %s" % src, file=sys.stderr)
        return 1
    data_at = HEADER + ENTRY * len(names)
    blobs = []
    for name in names:
        with open(os.path.join(src, name), "rb") as f:
            blob = f.read()
        blobs.append((name, blob))
        data_at += (len(blob) + 15) & ~15

    header = bytearray()
    header += b"ADSPFW01"
    header += struct.pack("<II", len(names), 0)
    offset = HEADER + ENTRY * len(names)
    body = bytearray()
    for name, blob in blobs:
        raw = name.encode()[:15]
        header += raw + b"\0" * (16 - len(raw))
        header += struct.pack("<II", offset, len(blob))
        body += blob
        pad = (-len(blob)) % 16
        body += b"\0" * pad
        offset += len(blob) + pad

    # one whole page of zeros after the last file: the reader maps a file's extent rounded up to a
    # page, and the last file ends inside the pack's last page (a 8364-byte adsp.mdt at the end).
    body += b"\0" * (-(len(header) + len(body)) % 16384)
    body += b"\0" * 16384
    with open(out, "wb") as f:
        f.write(header)
        f.write(body)
    total = len(header) + len(body)
    print("mk-fwpack: %s: %d files, %d bytes (%.1f MB)" % (out, len(names), total, total / 1048576.0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
