#!/usr/bin/env python3
"""Wrap the phone's BDF (bdwlan.elf) in ath12k's board-2.bin container.

Linux' ath12k reads board data from a file whose layout is
    header: magic 'BDF2' (0x42444632), version 2
    entry:  le32 ie_len, le32 name_len, ie_len bytes of data, name_len bytes of name
The name ath12k looks for on this radio is the one it prints at boot:
    bus=pci,vendor=17cb,device=1107,subsystem-vendor=17cb,subsystem-device=1107,qmi-chip-id=2,qmi-board-id=255

usage: make-board2.py BDF OUT [--version N] [--name NAME]
"""
import argparse
import struct

DEFAULT_NAME = ('bus=pci,vendor=17cb,device=1107,subsystem-vendor=17cb,'
                'subsystem-device=1107,qmi-chip-id=2,qmi-board-id=255')
MAGIC = 0x42444632          # 'BDF2'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bdf')
    ap.add_argument('out')
    ap.add_argument('--version', type=int, default=2, help='1 or 2 (ath12k uses 2)')
    ap.add_argument('--name', default=DEFAULT_NAME)
    a = ap.parse_args()

    data = open(a.bdf, 'rb').read()
    name = a.name.encode()
    entry = struct.pack('<II', len(data), len(name)) + data + name
    with open(a.out, 'wb') as f:
        f.write(struct.pack('<II', MAGIC, a.version))
        f.write(entry)
    print('%s: %d bytes of BDF, name %d bytes, image %d bytes'
          % (a.out, len(data), len(name), 8 + len(entry)))


if __name__ == '__main__':
    main()
