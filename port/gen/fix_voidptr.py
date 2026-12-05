#!/usr/bin/env python3
"""Fix void* → T* implicit conversion errors in C files compiled as C++.

Reads compiler error output from stdin and applies explicit casts.
Handles patterns like:
  T *x = expr;      -> T *x = (T *)expr;
  x = expr;         -> x = (T *)expr;  (where x is T*)
  x->field = expr;  -> x->field = (T *)expr;

Usage:
  cmake --build build/native -- -k 0 2>&1 | python3 port/gen/fix_voidptr.py [--dry-run]
"""
import re
import sys
from pathlib import Path
from collections import defaultdict

ROOT = Path(__file__).resolve().parents[2]

ASSIGN_RE = re.compile(
    r"^(.+):(\d+):(\d+): error: assigning to '(.+?)'(?: \(aka '.+?'\))? from incompatible type 'void \*'"
)
INIT_RE = re.compile(
    r"^(.+):(\d+):(\d+): error: cannot initialize a variable of type '(.+?)'(?: \(aka '.+?'\))? with an lvalue of type 'void \*'"
)

def fix_assignment(line, col, target_type):
    """Add an explicit cast to the RHS of an assignment at the given column."""
    idx = col - 1
    # Find the '=' sign near the column position
    # For assignments: search backwards from col for '='
    # For initializations: col points to the variable name, the '=' is after

    # Strategy: find the '=' sign, then wrap the RHS in (target_type)
    eq_pos = line.find('=', max(0, idx - 10))
    if eq_pos < 0:
        eq_pos = line.find('=', 0)
    if eq_pos < 0:
        return line, False

    # Skip == or !=
    if eq_pos > 0 and line[eq_pos - 1] in '!<>':
        eq_pos = line.find('=', eq_pos + 1)
        if eq_pos < 0:
            return line, False
    if eq_pos + 1 < len(line) and line[eq_pos + 1] == '=':
        eq_pos = line.find('=', eq_pos + 2)
        if eq_pos < 0:
            return line, False
        if eq_pos > 0 and line[eq_pos - 1] in '!<>':
            eq_pos = line.find('=', eq_pos + 1)
            if eq_pos < 0:
                return line, False
        if eq_pos + 1 < len(line) and line[eq_pos + 1] == '=':
            return line, False

    rhs_start = eq_pos + 1
    rhs = line[rhs_start:].lstrip()
    rhs_actual_start = rhs_start + (len(line[rhs_start:]) - len(line[rhs_start:].lstrip()))

    # Find the end of the RHS (semicolon at depth 0)
    depth = 0
    rhs_end = rhs_actual_start
    for i, c in enumerate(line[rhs_actual_start:]):
        if c in '({[':
            depth += 1
        elif c in ')}]':
            if depth == 0:
                break
            depth -= 1
        elif c == ';' and depth == 0:
            rhs_end = rhs_actual_start + i
            break
        elif c == ',' and depth == 0:
            rhs_end = rhs_actual_start + i
            break
    else:
        rhs_end = len(line.rstrip())

    rhs_text = line[rhs_actual_start:rhs_end].strip()
    if not rhs_text:
        return line, False

    # Don't double-cast
    if rhs_text.startswith(f'({target_type})'):
        return line, False

    new_line = line[:rhs_actual_start] + f'({target_type}){rhs_text}' + line[rhs_end:]
    return new_line, True

def main():
    dry_run = '--dry-run' in sys.argv

    errors = []
    for raw_line in sys.stdin:
        raw_line = raw_line.strip()
        m = ASSIGN_RE.match(raw_line) or INIT_RE.match(raw_line)
        if m:
            filepath = m.group(1)
            lineno = int(m.group(2))
            col = int(m.group(3))
            target_type = m.group(4)
            errors.append((filepath, lineno, col, target_type))

    print(f"Found {len(errors)} void* conversion errors")

    by_file = defaultdict(list)
    for filepath, lineno, col, target_type in errors:
        by_file[filepath].append((lineno, col, target_type))

    total_fixed = 0
    total_failed = 0

    for filepath, locs in sorted(by_file.items()):
        try:
            with open(filepath) as f:
                lines = f.readlines()
        except FileNotFoundError:
            continue

        changed = False
        file_fixed = 0
        for lineno, col, target_type in sorted(locs, key=lambda x: (x[0], x[1]), reverse=True):
            if lineno > len(lines):
                total_failed += 1
                continue

            old_line = lines[lineno - 1]
            new_line, did_fix = fix_assignment(old_line, col, target_type)
            if did_fix:
                lines[lineno - 1] = new_line
                changed = True
                file_fixed += 1
            else:
                total_failed += 1

        if changed:
            total_fixed += file_fixed
            rel = Path(filepath).relative_to(ROOT) if filepath.startswith(str(ROOT)) else filepath
            if dry_run:
                print(f"  Would fix {file_fixed} casts in {rel}")
            else:
                with open(filepath, 'w') as f:
                    f.writelines(lines)
                print(f"  Fixed {file_fixed} casts in {rel}")

    print(f"\nTotal: {total_fixed} fixed, {total_failed} failed")

if __name__ == "__main__":
    main()
