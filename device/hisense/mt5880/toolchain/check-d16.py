"""Check unstripped ARM objects/outputs while objdump can still distinguish code and data."""
import os
import re
import subprocess
import sys


# GNU objdump uses ARM mapping symbols ($a/$t/$d), including literal pools in .text.
# NEON data processing and structure transfers use F2/F3/F4 (A32), EF/FF/F9
# (T32). Also catch low-register lane transfers, and VFP accesses beyond d15.
vector = re.compile(rb'^\s*[0-9a-f]+:\s+([0-9a-f]{8}|[0-9a-f]{4} [0-9a-f]{4})\s+([vf][a-z0-9.]+)\s+([^@\n]+)', re.M)
upper = re.compile(rb'\b(?:q[0-9]+|d(?:1[6-9]|2[0-9]|3[01]))\b|\bd\d+\[')


def check(path):
    tool = os.environ.get('MT5880_OBJDUMP', 'arm-none-eabi-objdump')
    # Kbuild built-in.o files are ar archives of objects already checked individually.
    with open(path, 'rb') as fp:
        if fp.read(8) == b'!<arch>\n':
            return
    result = subprocess.check_output([tool, '-d', path])
    if b'file format elf32-littlearm' not in result:
        raise SystemExit('Expected an ARM ELF object or linked image: ' + path)
    if b'Disassembly of section' not in result:
        return  # data-only object with no executable section
    for match in vector.finditer(result):
        encoding, op, args = match.groups()
        prefixes = (b'ef', b'ff', b'f9') if b' ' in encoding else (b'f2', b'f3', b'f4')
        if encoding.startswith(prefixes) or op.startswith(b'vdup') or upper.search(args):
            raise SystemExit('%s: unsupported on MT5880: %s' % (path, match[0].strip().decode()))


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('usage: check-d16.py UNSTRIPPED_ELF ...')
    for name in sys.argv[1:]:
        check(name)
