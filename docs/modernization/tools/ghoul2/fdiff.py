#!/usr/bin/env python3
"""Prints the difference of a function between two copies that split.py wrote, the spaces normalised.

Usage: python -I fdiff.py <split.py's out folder> <file> <copy A> <copy B> <function> [<function> ...]
The copies are mp, ded and sp; the function ALL prints every function that differs.
"""
import difflib
import os
import re
import sys

split, f, a, b = sys.argv[1:5]
names = sys.argv[5:]


def load(c, n):
    p = os.path.join(split, f, c, n + ".txt")
    if not os.path.exists(p):
        return None
    return open(p, encoding="utf-8").read().split("\n")


def norm(lines):
    return [re.sub(r"\s+", " ", l).strip() for l in lines if l.strip()]


if names == ["ALL"]:
    names = sorted({os.path.splitext(x)[0] for x in os.listdir(os.path.join(split, f, a))} | {os.path.splitext(x)[0] for x in os.listdir(os.path.join(split, f, b))})
for n in names:
    la, lb = load(a, n), load(b, n)
    if la is None or lb is None:
        if names != ["ALL"]:
            print("### %s: only in %s" % (n, a if lb is None else b))
        continue
    d = list(difflib.unified_diff(norm(la), norm(lb), a, b, lineterm="", n=1))
    if d:
        print("### %s" % n)
        print("\n".join(d[2:]))
