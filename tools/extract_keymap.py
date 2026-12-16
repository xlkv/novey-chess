#!/usr/bin/env python3
"""Make keymap.bin for fpdoom from a firmware dump.
The Novey 118 Plus firmware keeps its keymap at 0x88234 (25 entries),
but unused cells are 0 instead of 0xFFFF, so fpdoom can't find it itself.
usage: extract_keymap.py flash.bin [offset] > keymap.bin"""
import struct, sys
data = open(sys.argv[1], 'rb').read()
off = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x88234
keys = list(struct.unpack_from('<25H', data, off))
sys.stdout.buffer.write(struct.pack('<40H', *(keys + [0xFFFF] * 15)))
