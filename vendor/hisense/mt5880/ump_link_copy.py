"""Correct the local symbol count for LLD in the link-only copy of stock libUMP."""
from pathlib import Path
import struct
import sys

data = bytearray(Path(sys.argv[1]).read_bytes())
if data[:6] != b'\x7fELF\x01\x01':
    raise ValueError('Expected little-endian ELF32')
shoff, = struct.unpack_from('<I', data, 32)
stride, count = struct.unpack_from('<HH', data, 46)
for off in range(shoff, shoff + stride * count, stride):
    _, kind, _, _, start, size, _, info, _, entsize = struct.unpack_from('<10I', data, off)
    if kind != 11:  # SHT_DYNSYM
        continue
    # Index zero is the sole local entry. No loadable data is changed.
    if (info not in (0, 1) or entsize != 16 or data[start:start+16] != bytes(16)
            or any(data[i+12] >> 4 == 0 for i in range(start+16, start+size, 16))):
        raise ValueError('Unexpected UMP dynamic symbols')
    struct.pack_into('<I', data, off+28, 1)
    Path(sys.argv[2]).write_bytes(data)
    break
else:
    raise ValueError('Missing dynamic symbol table')
