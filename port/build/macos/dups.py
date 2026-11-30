#!/usr/bin/env python3
"""usage: dups.py LINK.LOG WEAKDIR  -- from ld's "duplicate symbol" report, writes WEAKDIR/<object>.txt listing, per object
that is not the first (link order) to define a symbol, the symbols to weaken (see ir2macho.weaken). Prints the objects."""
import os
import re
import sys

log, weakdir = sys.argv[1], sys.argv[2]
os.makedirs(weakdir, exist_ok=True)
symbol = None
objects = {}
files = []
def flush():
    global files
    if symbol and len(files) > 1:
        for f in files[1:]:
            objects.setdefault(f, set()).add(symbol)
    files = []
for line in open(log, errors="replace"):
    m = re.match(r"^duplicate symbol '(.*)' in:", line)
    if m:
        flush()
        symbol = m.group(1)[1:] if m.group(1).startswith("_") else m.group(1)
        continue
    m = re.match(r"^    (\S+\.o)\s*$", line)
    if m and symbol:
        files.append(m.group(1))
flush()
for f, syms in objects.items():
    path = os.path.join(weakdir, os.path.basename(f) + ".txt")
    old = set(open(path).read().split("\n")) if os.path.exists(path) else set()
    open(path, "w").write("\n".join(sorted(old | syms | {""}) ))
    print(f)
