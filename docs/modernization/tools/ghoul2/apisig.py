#!/usr/bin/env python3
"""Compares the Ghoul2 calls (G2API_) of the multiplayer's and the single player's renderer interfaces (refexport_t).

Usage: python -I apisig.py src/codemp/rd-common/tr_public.h src/code/rd-common/tr_public.h
Prints the calls of the same signature, those whose signatures differ (each with both), and those of one tree only.
"""
import re
import sys


def decls(path):
    text = open(path, encoding="utf-8").read()
    text = re.sub(r"//[^\n]*", "", text)
    out = {}
    for m in re.finditer(r"([^;{}]*?\(\s*\*\s*(G2API_\w+)\s*\)\s*\(([^;]*?)\))\s*;", text, re.S):
        name = m.group(2)
        ret = re.sub(r"\s+", " ", m.group(1).split("(")[0]).strip()
        args = re.sub(r"\s+", " ", m.group(3)).strip()
        out[name] = (ret, args)
    return out


mp, sp = decls(sys.argv[1]), decls(sys.argv[2])
same = [n for n in mp if n in sp and mp[n] == sp[n]]
print("same in both (%d): %s" % (len(same), ", ".join(sorted(same))))
print()
print("different:")
for n in sorted(set(mp) & set(sp)):
    if mp[n] != sp[n]:
        print("  %s\n    mp: %s (%s)\n    sp: %s (%s)" % (n, mp[n][0], mp[n][1], sp[n][0], sp[n][1]))
print()
print("mp only: %s" % ", ".join(sorted(set(mp) - set(sp))))
print("sp only: %s" % ", ".join(sorted(set(sp) - set(mp))))
