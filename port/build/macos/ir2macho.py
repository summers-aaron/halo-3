#!/usr/bin/env python3
"""Retarget textual LLVM IR emitted for x86_64-pc-windows-msvc-elf (MS C++ ABI, LLP64) to Mach-O.

The game code needs the MS C++ ABI and a 4-byte `long`; clang only offers that for windows-msvc triples, whose object
format cannot be Mach-O (the -macho suffix forces Darwin's LP64). The frontend therefore emits IR for the ELF triple and
this script strips what Mach-O cannot express (the triple/datalayout, COMDATs) so `clang -x ir --target=x86_64-apple-macos`
can lower it. Usage: ir2macho.py in.ll out.ll [--weak symbols.txt] [libc-map ...]

With a libc map ("old new" per line: port/sdk/runtime/ms_libc_linux64.map) the game's references to host libc/libm
functions are renamed foo -> __ms_foo, the Win64 ms_abi forwarders (libc_msabi_macos.c): the Linux build does the same
with llvm-objcopy at link time (elf-names.sh).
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
        if m.group(1) == 'llvm.metadata':
            return m.group(0)
        name = re.sub(r'[^A-Za-z0-9_.]', '_', m.group(1)).lstrip('.')[:16] or 'port'
        attrs = ',regular,pure_instructions' if seg == '__TEXT' else ''
        return 'section "%s,%s%s"' % (seg, name, attrs)
    return SECTION.sub(repl, line)


def load_map(path):
    names = {}
    for line in open(path):
        parts = line.split()
        if len(parts) == 2 and not line.startswith('#'):
            names[parts[0]] = parts[1]
    return names


def rename_libc(text: str, names) -> str:
    pattern = re.compile(r'@(' + '|'.join(re.escape(n) for n in sorted(names, key=len, reverse=True)) + r')(?![\w.$@?])')
    return pattern.sub(lambda m: '@' + names[m.group(1)], text)


def weaken(text: str, symbols) -> str:
    """Makes the definitions of `symbols` weak: ld64 has no --allow-multiple-definition (the Linux link's way of
    letting the decompilation define a name twice), but a weak definition yields to a strong one and coalesces with
    another weak one. build.sh weakens every definition but the first (link order) that ld reports as a duplicate."""
    if not symbols:
        return text
    out = []
    for line in text.split('\n'):
        if line.startswith('define '):
            m = re.match(r'^define .*?@(?:"([^"]+)"|([\w.$]+))\(', line)
            if m and (m.group(1) or m.group(2)) in symbols:
                line = 'define weak ' + line[len('define '):]
                line = re.sub(r'^define weak (?:(?:internal|linkonce_odr|weak_odr|external|private|linkonce|dso_local) )+', 'define weak ', line)
        elif line.startswith('@'):
            m = re.match(r'^@(?:"([^"]+)"|([\w.$]+)) = ', line)
            if m and (m.group(1) or m.group(2)) in symbols and ' external ' not in line.split('global')[0] + ' ':
                head = m.group(0)
                rest = line[len(head):]
                if not rest.startswith(('external ', 'weak ')):
                    rest = re.sub(r'^(?:(?:internal|linkonce_odr|weak_odr|private|linkonce|dso_local) )+', '', rest)
                    line = head + 'weak ' + rest
        out.append(line)
    return '\n'.join(out)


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
    args = sys.argv[1:]
    weak = set()
    if '--weak' in args:
        i = args.index('--weak')
        weak = {l.strip() for l in open(args[i + 1]) if l.strip()}
        del args[i:i + 2]
    with open(args[0], encoding='utf-8', errors='surrogateescape') as f:
        data = f.read()
    text = weaken(convert(data), weak)
    names = {}
    for path in args[2:]:
        names.update(load_map(path))
    if names:
        text = rename_libc(text, names)
    with open(args[1], 'w', encoding='utf-8', errors='surrogateescape') as f:
        f.write(text)
