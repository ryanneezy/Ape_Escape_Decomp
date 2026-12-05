#!/usr/bin/env python3
"""Diff two per-tick state traces (JSONL) and report the first divergence.

    python3 tools/harness/trace/trace_diff.py traces/redux_demo1.jsonl traces/native_demo1.jsonl
    python3 tools/harness/trace/trace_diff.py A B --spec tools/harness/trace/trace_fields.json --context 5
    python3 tools/harness/trace/trace_diff.py A B --align-on game.room   # skip boot-timing skew

Exit status: 0 = traces agree for every common tick, 1 = divergence, 2 = usage/format error.
Tolerances come from the spec's "tol" per field (default exact). Hash mismatches are reported
but by default only fail when --strict-hashes is given (hashes cover memory the port may
legitimately lay out differently during bring-up).
"""
import argparse
import json
import sys


def load(path):
    rows = []
    with open(path) as fh:
        for n, line in enumerate(fh, 1):
            line = line.strip()
            if not line:
                continue
            try:
                rows.append(json.loads(line))
            except json.JSONDecodeError as e:
                sys.stderr.write("%s:%d: bad JSON: %s\n" % (path, n, e))
                sys.exit(2)
    return rows


def first_tick_where(rows, field):
    """First index where `field` changes from its first value (a sync point)."""
    if not rows:
        return 0
    first = rows[0]["f"].get(field)
    for i, r in enumerate(rows):
        if r["f"].get(field) != first:
            return i
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("expected")
    ap.add_argument("actual")
    ap.add_argument("--spec", default="tools/harness/trace/trace_fields.json")
    ap.add_argument("--context", type=int, default=3)
    ap.add_argument("--align-on", help="field whose first change aligns both traces")
    ap.add_argument("--strict-hashes", action="store_true")
    ap.add_argument("--max-report", type=int, default=20)
    a = ap.parse_args()

    tol = {}
    try:
        with open(a.spec) as fh:
            for f in json.load(fh)["fields"]:
                tol[f["name"]] = f.get("tol", 0)
    except FileNotFoundError:
        pass

    exp, act = load(a.expected), load(a.actual)
    oe = oa = 0
    if a.align_on:
        oe, oa = first_tick_where(exp, a.align_on), first_tick_where(act, a.align_on)
        print("aligned on %s: expected+%d, actual+%d" % (a.align_on, oe, oa))
    exp, act = exp[oe:], act[oa:]
    n = min(len(exp), len(act))
    if n == 0:
        print("no common ticks")
        return 2

    reports = []
    first_bad = None
    hash_bad = None
    for i in range(n):
        fe, fa = exp[i]["f"], act[i]["f"]
        bad = []
        for k in fe:
            if k not in fa:
                bad.append((k, fe[k], "<missing>"))
            elif abs(fe[k] - fa[k]) > tol.get(k, 0):
                bad.append((k, fe[k], fa[k]))
        hb = [k for k, v in exp[i].get("h", {}).items() if act[i].get("h", {}).get(k) not in (None, v)]
        if hb and hash_bad is None:
            hash_bad = (i, hb)
        if bad or (hb and a.strict_hashes):
            if first_bad is None:
                first_bad = i
            if len(reports) < a.max_report:
                reports.append((i, bad, hb))

    print("compared %d ticks (expected %d, actual %d)" % (n, len(exp), len(act)))
    if hash_bad:
        print("first memory-hash difference at tick %d: %s" % (hash_bad[0] + oe, ", ".join(hash_bad[1])))
    if first_bad is None:
        print("OK: all sampled fields agree")
        return 0

    print("DIVERGED at tick %d (expected file tick %s)" % (first_bad, exp[first_bad].get("tick")))
    lo = max(0, first_bad - a.context)
    keys = sorted(set(k for _, bad, _ in reports[:1] for k, _, _ in bad)) or sorted(exp[first_bad]["f"])
    print("context (field: expected / actual):")
    for i in range(lo, min(n, first_bad + a.context + 1)):
        mark = ">>" if i == first_bad else "  "
        cells = ["%s: %s / %s" % (k, exp[i]["f"].get(k), act[i]["f"].get(k)) for k in keys]
        print("%s tick %-6d %s" % (mark, i, "   ".join(cells)))
    print("divergent ticks (first %d):" % len(reports))
    for i, bad, hb in reports:
        desc = ", ".join("%s %s!=%s" % b for b in bad)
        if hb:
            desc += ("; " if desc else "") + "hash " + ",".join(hb)
        print("  tick %d: %s" % (i, desc))
    return 1


if __name__ == "__main__":
    sys.exit(main())
