#!/usr/bin/env python3
"""Splits the three renderers' copies of the Ghoul2 and models' files into their top-level functions and compares them.

The copies: the multiplayer client's (mp, src/codemp/rd-vanilla), its dedicated server's (ded, src/codemp/rd-dedicated)
and the single player's (sp, src/code/rd-vanilla). A function starts at a line holding only "{" after its signature and
ends at the next line holding only "}" or "};"; what lies outside the functions goes to "<toplevel>". Two functions of
one name get "#2" after the name. Limits: a signature ending with "{ //" is not seen (its function falls into
<toplevel>), nor is a function defined twice in the branches of an #if (the second copy too).

Usage: python -I split.py <repo> <out folder>
Writes <out folder>/<file>/<copy>/<function>.txt and prints, per file and function, its first line in each copy and the
number of lines that differ between two copies once the spaces are normalised ("=" the same, "-" absent).
"""
import difflib
import os
import re
import sys

REPO = sys.argv[1]
OUT = sys.argv[2]
COPIES = {"mp": "src/codemp/rd-vanilla", "ded": "src/codemp/rd-dedicated", "sp": "src/code/rd-vanilla"}
FILES = ["G2_API", "G2_bolts", "G2_bones", "G2_misc", "G2_surfaces", "tr_model", "tr_ghoul2"]
NAME = re.compile(r"([A-Za-z_][A-Za-z0-9_:~]*(?:operator\s*\S+)?)\s*\(")


def split(path):
    lines = open(path, encoding="utf-8", errors="replace").read().split("\n")
    funcs = {}
    rest = []
    i = 0
    used = set()
    while i < len(lines):
        if lines[i] == "{":
            # signature: preceding lines back to a blank line, a comment-only line or a line ending with ; or }
            j = i - 1
            while j >= 0 and lines[j].strip() and not lines[j].startswith("//") and not lines[j].rstrip().endswith((";", "}")) and not lines[j].startswith("#"):
                j -= 1
            sig = " ".join(lines[j + 1 : i])
            m = NAME.search(sig)
            name = m.group(1) if m else "anon@%d" % i
            k = i + 1
            while k < len(lines) and lines[k] != "}" and lines[k] != "};":
                k += 1
            body = lines[j + 1 : k + 1]
            # drop the signature lines already pushed into rest
            if i - j - 1 > 0:
                del rest[len(rest) - (i - j - 1) :]
            key = name
            n = 2
            while key in used:
                key = "%s#%d" % (name, n)
                n += 1
            used.add(key)
            funcs[key] = (j + 2, body)
            i = k + 1
            continue
        rest.append(lines[i])
        i += 1
    funcs["<toplevel>"] = (0, rest)
    return funcs


def norm(body):
    out = []
    for line in body:
        s = re.sub(r"\s+", " ", line).strip()
        if s:
            out.append(s)
    return out


def ndiff(a, b):
    return sum(1 for l in difflib.unified_diff(a, b, lineterm="", n=0) if l[:1] in "+-" and not l.startswith(("+++", "---")))


for f in FILES:
    # a file written once has no copies left to compare (src/shared/ghoul2/engine)
    if not all(os.path.exists(os.path.join(REPO, d, f + ".cpp")) for d in COPIES.values()):
        print("=== %s: written once, src/shared/ghoul2/engine/%s.cpp" % (f, f))
        continue
    parts = {c: split(os.path.join(REPO, d, f + ".cpp")) for c, d in COPIES.items()}
    names = []
    for c in COPIES:
        for n in parts[c]:
            if n not in names:
                names.append(n)
    print("=== %s" % f)
    print("%-48s %6s %6s %6s  %s" % ("function", "mp", "ded", "sp", "mp~ded mp~sp ded~sp"))
    for n in names:
        row = []
        bodies = {}
        for c in COPIES:
            if n in parts[c]:
                line, body = parts[c][n]
                row.append(str(line))
                bodies[c] = norm(body)
                d = os.path.join(OUT, f, c)
                os.makedirs(d, exist_ok=True)
                open(os.path.join(d, n.replace(":", "_").replace("<", "").replace(">", "").replace("#", "_") + ".txt"), "w", newline="\n").write("\n".join(body) + "\n")
            else:
                row.append("-")

        def cmp(a, b):
            if a not in bodies or b not in bodies:
                return "-"
            d = ndiff(bodies[a], bodies[b])
            return "=" if d == 0 else str(d)

        print("%-48s %6s %6s %6s  %6s %6s %6s" % (n[:48], row[0], row[1], row[2], cmp("mp", "ded"), cmp("mp", "sp"), cmp("ded", "sp")))
