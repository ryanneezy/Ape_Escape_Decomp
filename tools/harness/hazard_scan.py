#!/usr/bin/env python3
"""Portability hazard census for the Ape Escape decomp -> native port.

Scans src/ and include/ for the constructs that break when the game C is
compiled for a 64-bit host instead of the PS1. It needs no disc and no build.

Usage:
    python3 tools/harness/hazard_scan.py                 # summary to stdout
    python3 tools/harness/hazard_scan.py --md out.md     # full report
    python3 tools/harness/hazard_scan.py --json out.json # machine-readable
    python3 tools/harness/hazard_scan.py --baseline docs/hazards.baseline.json
        # compare against a saved census; exit 1 if any category grew

Run from the repository root. Categories are documented in CATEGORIES below
and in docs/ARCHITECTURE.md ("Hazard classes").
"""
import argparse
import json
import os
import re
import sys
from collections import Counter, defaultdict

PSYQ_HW_CALLS = (
    "DrawOTag|DrawOTagEnv|DrawPrim|LoadImage|StoreImage|MoveImage|ClearImage|ClearImage2|"
    "PutDispEnv|PutDrawEnv|SetDispMask|ResetGraph|DrawSync|DrawSyncCallback|SetGraphDebug|"
    "VSync|VSyncCallback|SetVideoMode|"
    "Cd[A-Z][A-Za-z]*|St[A-Z][A-Za-z]*|Dec[A-Z][A-Za-z]*|"
    "Pad[A-Z][a-z][A-Za-z]*(?<!_)|PadInit[A-Za-z]*|"
    "MemCard[A-Za-z]+|"
    "Spu[A-Z][A-Za-z]*|Ss[A-Z][A-Za-z]*|"
    "SetRCnt|GetRCnt|StartRCnt|StopRCnt|ResetRCnt|"
    "EnterCriticalSection|ExitCriticalSection|OpenEvent|CloseEvent|EnableEvent|DisableEvent|"
    "TestEvent|WaitEvent|ChangeClearPAD|ChangeClearRCnt|StopCallback|ResetCallback|"
    "InterruptCallback|DMACallback|_96_init|_96_remove|Exec|LoadExec|FlushCache"
)

CATEGORIES = [
    # key, description, regex
    ("scratchpad", "PS1 scratchpad (0x1F800000) accessed by address",
     re.compile(r"0x1F800[0-9A-Fa-f]{3}\b|D_1F800[0-9A-Fa-f]{3}")),
    ("hw_register", "Memory-mapped hardware registers (0x1F801xxx / 0x1F802xxx)",
     re.compile(r"0x1F80[12][0-9A-Fa-f]{3}\b")),
    ("fixed_ram_literal", "Integer literal used as a RAM/code address (cast 0x80xxxxxx)",
     re.compile(r"\)\s*0x80[0-9A-Fa-f]{6}\b")),
    ("ot_24bit_link", "24-bit ordering-table / packet links (& 0xFFFFFF, | 0xFFFFFF, << 24 tags)",
     re.compile(r"0x[0]*FFFFFF\b|0x00FFFFFF\b")),
    ("ptr_to_int", "Pointer converted to a 32-bit integer",
     re.compile(r"\((?:s32|u32|int|unsigned int|long|unsigned long)\)\s*&|"
                r"\((?:s32|u32|int)\)\s*[A-Za-z_][A-Za-z0-9_]*(?:Ptr|ptr|Base|base|Buf|buf|Addr|addr)\b")),
    ("int_to_ptr", "32-bit integer converted to a pointer",
     re.compile(r"\(\s*(?:void|u8|s8|u16|s16|u32|s32|char|[A-Z][A-Za-z0-9_]*)\s*\*+\s*\)\s*\(?\s*"
                r"(?:[a-z][A-Za-z0-9_]*(?:\.|->)?[A-Za-z0-9_]*\s*[+\-]|0x[0-9A-Fa-f]+\s*[+\-])")),
    ("func_ptr_literal", "Function pointer built from a literal code address",
     re.compile(r"\(\s*[A-Za-z0-9_ ]+\(\s*\*\s*\)\s*\([^)]*\)\s*\)\s*0x80[0-9A-Fa-f]{6}")),
    ("gte_macro", "GTE coprocessor macros (need a software GTE)",
     re.compile(r"\bgte_[A-Za-z0-9_]+\b")),
    ("inline_asm", "Inline assembly",
     re.compile(r"__asm__|\basm\s*\(")),
    ("psyq_hw_call", "Psy-Q hardware library calls (need a HAL implementation)",
     re.compile(r"\b(?:" + PSYQ_HW_CALLS + r")\s*\(")),
    ("vsync_wait", "VSync waits / frame pacing points",
     re.compile(r"\bVSync\s*\(")),
    ("extern_asm_data", "Data still defined only in the disassembly (extern D_ with no C definition)",
     None),  # computed separately
]

SRC_DIRS = ("src", "include")
EXTS = (".c", ".h", ".inc")


def iter_files(root):
    for d in SRC_DIRS:
        base = os.path.join(root, d)
        for dirpath, _, files in os.walk(base):
            for f in files:
                if f.endswith(EXTS):
                    yield os.path.join(dirpath, f)


def strip_comments(text):
    # keep line structure so line numbers stay right
    def repl(m):
        return "\n" * m.group(0).count("\n")
    text = re.sub(r"/\*.*?\*/", repl, text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


RE_EXTERN_D = re.compile(r"^\s*extern\s+[^;()]*?\b(D_[0-9A-Fa-f]{8}[A-Za-z0-9_]*)\s*(?:\[[^\]]*\])*\s*;", re.M)
RE_DEF_D = re.compile(r"^(?!\s*extern)[^;(){}#]*?\b(D_[0-9A-Fa-f]{8}[A-Za-z0-9_]*)\s*(?:\[[^\]]*\])*\s*(?:=|;)", re.M)
RE_PTR_FIELD = re.compile(r"^\s*(?:const\s+)?(?:struct\s+)?[A-Za-z_][A-Za-z0-9_]*\s*\*+\s*[A-Za-z_][A-Za-z0-9_]*\s*(?:\[[^\]]*\])?\s*;")
RE_FNPTR_FIELD = re.compile(r"^\s*[A-Za-z_][A-Za-z0-9_ ]*\(\s*\*\s*[A-Za-z_][A-Za-z0-9_]*\s*\)\s*\(")


def struct_pointer_fields(text):
    """Count pointer-typed and function-pointer fields inside struct bodies."""
    count = fn = 0
    depth = 0
    in_struct = False
    for line in text.splitlines():
        if re.search(r"\b(struct|union)\b[^;]*\{", line):
            in_struct = True
        if in_struct and depth >= 1:
            if RE_FNPTR_FIELD.match(line):
                fn += 1
            elif RE_PTR_FIELD.match(line):
                count += 1
        depth += line.count("{") - line.count("}")
        if depth <= 0:
            in_struct = False
            depth = 0
    return count, fn


def scan(root):
    hits = defaultdict(list)          # cat -> [(file, line, text)]
    per_file = defaultdict(Counter)   # file -> Counter(cat)
    externs = {}
    defined = set()
    ptr_fields = fn_fields = 0
    for path in iter_files(root):
        rel = os.path.relpath(path, root)
        with open(path, encoding="utf-8", errors="replace") as fh:
            raw = fh.read()
        text = strip_comments(raw)
        for m in RE_EXTERN_D.finditer(text):
            externs.setdefault(m.group(1), rel)
        for m in RE_DEF_D.finditer(text):
            defined.add(m.group(1))
        if rel.startswith("include") or rel.endswith(".h"):
            p, f = struct_pointer_fields(text)
            ptr_fields += p
            fn_fields += f
        lines = text.splitlines()
        for i, line in enumerate(lines, 1):
            for key, _, rx in CATEGORIES:
                if rx is None:
                    continue
                n = len(rx.findall(line))
                if n:
                    per_file[rel][key] += n
                    if len(hits[key]) < 4000:
                        hits[key].append((rel, i, line.strip()[:160]))
    asm_data = sorted(set(externs) - defined)
    for name in asm_data:
        per_file[externs[name]]["extern_asm_data"] += 1
        hits["extern_asm_data"].append((externs[name], 0, name))
    totals = Counter()
    for c in per_file.values():
        totals.update(c)
    totals["struct_pointer_field"] = ptr_fields
    totals["struct_fnptr_field"] = fn_fields
    return totals, per_file, hits


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=".")
    ap.add_argument("--md")
    ap.add_argument("--json")
    ap.add_argument("--baseline")
    ap.add_argument("--top", type=int, default=15)
    a = ap.parse_args()
    if not os.path.isdir(os.path.join(a.root, "src")):
        sys.exit("run from the decomp repository root (no src/ here)")
    totals, per_file, hits = scan(a.root)

    desc = {k: d for k, d, _ in CATEGORIES}
    desc["struct_pointer_field"] = "Pointer-typed struct fields in headers (4 bytes on PS1, 8 natively)"
    desc["struct_fnptr_field"] = "Function-pointer struct fields in headers"
    order = [k for k, _, _ in CATEGORIES] + ["struct_pointer_field", "struct_fnptr_field"]

    print("Hazard census (%d files with hits)" % len(per_file))
    for k in order:
        print("  %-22s %6d  %s" % (k, totals.get(k, 0), desc[k]))

    if a.md:
        out = ["# Portability hazard census", "",
               "Generated by `tools/harness/hazard_scan.py`. Counts are matches, not unique sites.", "",
               "| category | count | meaning |", "|---|---|---|"]
        for k in order:
            out.append("| `%s` | %d | %s |" % (k, totals.get(k, 0), desc[k]))
        out += ["", "## Files with the most hazards", "", "| file | total | top categories |", "|---|---|---|"]
        ranked = sorted(per_file.items(), key=lambda kv: -sum(kv[1].values()))[: a.top * 3]
        for f, c in ranked:
            tops = ", ".join("%s %d" % (k, v) for k, v in c.most_common(4))
            out.append("| `%s` | %d | %s |" % (f, sum(c.values()), tops))
        for k in order:
            if k not in hits:
                continue
            out += ["", "## `%s` (first %d of %d)" % (k, min(a.top, len(hits[k])), len(hits[k])), ""]
            for f, ln, t in hits[k][: a.top]:
                out.append("- `%s:%d` `%s`" % (f, ln, t.replace("`", "'")))
        os.makedirs(os.path.dirname(os.path.abspath(a.md)), exist_ok=True)
        with open(a.md, "w") as fh:
            fh.write("\n".join(out) + "\n")
        print("wrote", a.md)

    if a.json:
        os.makedirs(os.path.dirname(os.path.abspath(a.json)), exist_ok=True)
        with open(a.json, "w") as fh:
            json.dump({"totals": dict(totals),
                       "per_file": {f: dict(c) for f, c in per_file.items()}}, fh, indent=1, sort_keys=True)
        print("wrote", a.json)

    if a.baseline:
        with open(a.baseline) as fh:
            base = json.load(fh)["totals"]
        grew = {k: (base.get(k, 0), totals.get(k, 0)) for k in order
                if totals.get(k, 0) > base.get(k, 0) and k not in ("struct_pointer_field",)}
        if grew:
            print("hazards grew vs baseline:")
            for k, (b, n) in grew.items():
                print("  %s: %d -> %d" % (k, b, n))
            sys.exit(1)
        print("no category grew vs baseline")


if __name__ == "__main__":
    main()
