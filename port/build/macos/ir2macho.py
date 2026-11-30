#!/usr/bin/env python3
"""Retarget textual LLVM IR emitted for x86_64-pc-windows-msvc-elf (MS C++ ABI, LLP64) to Mach-O.

The game code needs the MS C++ ABI and a 4-byte `long`; clang only offers that for windows-msvc triples, whose object
format cannot be Mach-O (the -macho suffix forces Darwin's LP64). The frontend therefore emits IR for the ELF triple and
this script strips what Mach-O cannot express (the triple/datalayout, COMDATs) so `clang -x ir --target=x86_64-apple-macos`
can lower it. Usage: ir2macho.py in.ll out.ll
"""
import re
import sys

COMDAT_DEF = re.compile(r'^\$(?:"[^"]*"|[^\s=]+)\s*=\s*comdat\s+\w+\s*$')
SECTION = re.compile(r'section "([^",]*)"')
COMDAT_REF = re.compile(r',?\s+comdat(?:\(\$(?:"[^"]*"|[^)\s]+)\))?(?=[,\s{]|$)')


def fix_section(line: str) -> str:
    # Mach-O section specifiers are "SEGMENT,section" with a section name of at most 16 characters.
    seg = '__TEXT' if line.startswith(('define', 'declare')) else '__DATA'

    def repl(m):
        name = re.sub(r'[^A-Za-z0-9_.]', '_', m.group(1)).lstrip('.')[:16] or 'port'
        return 'section "%s,%s"' % (seg, name)
    return SECTION.sub(repl, line)


def convert(text: str) -> str:
    out = []
    for line in text.split('\n'):
        if line.startswith('target triple') or line.startswith('target datalayout'):
            continue
        if COMDAT_DEF.match(line):
            continue
        if 'comdat' in line:
            line = COMDAT_REF.sub('', line)
        if 'section "' in line:
            line = fix_section(line)
        out.append(line)
    return '\n'.join(out)


if __name__ == '__main__':
    with open(sys.argv[1], encoding='utf-8', errors='surrogateescape') as f:
        data = f.read()
    with open(sys.argv[2], 'w', encoding='utf-8', errors='surrogateescape') as f:
        f.write(convert(data))
