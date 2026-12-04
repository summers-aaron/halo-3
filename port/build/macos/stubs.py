#!/usr/bin/env python3
"""Stubs for the symbols the macOS link leaves undefined (the decompilation's unfinished corners).

usage: stubs.py LINK.LOG > stubs.s     (LINK.LOG: ld's "Undefined symbols" report)

  function  reports its own name through port_stub_called (port/sdk/runtime/stub_report.c) and stops;
  data      zeroed storage (4 KiB).
The rasterizer's globals are one datum under two spellings (the C names the game declares, the C++ names its owner
defines): the second spelling is an alias, bound by `-alias` at link time (stubs.py --aliases).
"""
import re
import sys

ALIASES = [
    ("?g_device@c_rasterizer@@0PEAUD3DDevice@@EA", "g_rasterizer_device"),
    ("?g_current_alpha_blend_mode@c_rasterizer@@0W4e_alpha_blend_mode@1@A", "g_rasterizer_alpha_blend_mode"),
    ("?g_current_z_buffer_mode@c_rasterizer@@0W4e_z_buffer_mode@1@A", "g_rasterizer_current_z_buffer_mode"),
    ("?m_use_floating_point_z_buffer@c_rasterizer@@0_NA", "g_rasterizer_use_floating_point_z_buffer"),
]
DATA_C = re.compile(r"^(g_|k_|png_[A-Z]|png_signature)")


def undefined(path):
    names = []
    for line in open(path, errors="replace"):
        m = re.match(r'^  "(.*)", referenced from', line)
        if m:
            names.append(m.group(1))
    return names


def is_data(name):
    if name.startswith("?"):
        return "@@3" in name or "@@0" in name or "@@2" in name  # global / private static / public static member data
    return bool(DATA_C.match(name))


def main():
    if sys.argv[1] == "--aliases":
        for base, alias in ALIASES:
            print("-Wl,-alias,_%s,_%s" % (base, alias))
        return
    names = undefined(sys.argv[1])
    alias_targets = {alias for _, alias in ALIASES}
    base_names = {base for base, _ in ALIASES}
    out = ["\t.text"]
    for sym in names:
        asm = sym  # ld reports the Mach-O spelling (leading underscore included)
        bare = sym[1:] if sym.startswith("_") else sym
        if bare in alias_targets or sym in alias_targets:
            continue
        if sym in ("___real_main",):
            continue
        quoted = '"%s"' % asm if re.search(r"[^A-Za-z0-9_.$]", asm) else asm
        if is_data(bare) or is_data(sym):
            out.append("\t.globl %s\n\t.zerofill __DATA,__bss,%s,4096,4" % (quoted, quoted))
        else:
            label = bare
            out.append(
                "\t.globl %s\n\t.p2align 4\n%s:\n\tleaq\t.Lname_%d(%%rip), %%rdi\n\txorl\t%%esi, %%esi\n"
                "\tsubq\t$8, %%rsp\n\tcallq\t_port_stub_called\n\taddq\t$8, %%rsp\n\tretq\n"
                "\t.section __TEXT,__cstring,cstring_literals\n.Lname_%d:\n\t.asciz \"%s\"\n\t.text"
                % (quoted, quoted, len(out), len(out), label.replace('"', '\\"')))
    # the aliases' storage: the first spelling is the datum
    for base, _ in ALIASES:
        if "_" + base in names:
            out.append('\t.globl "_%s"\n\t.zerofill __DATA,__bss,"_%s",4096,4' % (base, base))
    print("\n".join(out))


main()
