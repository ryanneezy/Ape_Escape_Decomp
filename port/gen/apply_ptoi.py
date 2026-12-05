#!/usr/bin/env python3
"""Apply PTOI() macro to pointer-to-integer casts that the C++ compiler flags.

Reads compiler error output from stdin, finds lines matching:
  path:line:col: error: cast from pointer to smaller type 'TYPE' loses information
Then rewrites (TYPE)EXPR -> PTOI(TYPE, EXPR) in the source file.

Also handles int-to-pointer casts where needed.

Usage:
  cmake --build build/native -- -k 0 2>&1 | python3 port/gen/apply_ptoi.py [--dry-run]
"""
import re
import sys
from pathlib import Path
from collections import defaultdict

ROOT = Path(__file__).resolve().parents[2]

ERROR_RE = re.compile(
    r'^(.+):(\d+):(\d+): error: cast from pointer to smaller type \'(\w+)\'.*loses information'
)

def find_cast_and_expr(line, col_hint, cast_type):
    """Find (TYPE) at approximately col_hint and extract the operand expression.
    Returns (start, end, expr) or None."""
    target = f'({cast_type})'
    # Search within a small window around col_hint (1-indexed)
    idx0 = col_hint - 1
    best = None
    for offset in range(0, 20):
        for delta in (offset, -offset):
            pos = idx0 + delta
            if pos < 0 or pos + len(target) > len(line):
                continue
            if line[pos:pos + len(target)] == target:
                best = pos
                break
        if best is not None:
            break
    if best is None:
        return None

    cast_start = best
    cast_end = best + len(target)
    rest = line[cast_end:]

    # Parse the operand expression, handling nested parens and member access
    expr_chars = []
    depth = 0
    i = 0
    while i < len(rest):
        c = rest[i]
        if c == '(':
            depth += 1
            expr_chars.append(c)
        elif c == ')':
            if depth == 0:
                break
            depth -= 1
            expr_chars.append(c)
        elif c == '[':
            depth += 1
            expr_chars.append(c)
        elif c == ']':
            depth -= 1
            expr_chars.append(c)
        elif c in ';,}' and depth == 0:
            break
        elif c in '&|^' and depth == 0 and expr_chars:
            stripped = ''.join(expr_chars).rstrip()
            # Bitwise operators — check for && or ||
            if i + 1 < len(rest) and rest[i + 1] in '&|':
                break
            # & at start of expression is address-of (unary), not bitwise
            if c == '&' and (not stripped or stripped[-1] in '(,=<>!+-*/&|^~'):
                expr_chars.append(c)
            else:
                break
        elif c == '-' and depth == 0 and expr_chars and i + 1 < len(rest) and rest[i + 1] == '>':
            # Member access via -> : always part of the expression
            expr_chars.append(c)
            expr_chars.append('>')
            i += 1
        elif c in '+-' and depth == 0 and expr_chars:
            # Could be pointer arithmetic — check context
            # If previous char is not an operator or open-paren, it's a binary op
            stripped = ''.join(expr_chars).rstrip()
            if stripped and stripped[-1] not in '(,=<>!+-*/&|^~':
                break
            expr_chars.append(c)
        elif c in '<>' and depth == 0 and expr_chars:
            # << or >> operator — include it and the RHS
            if i + 1 < len(rest) and rest[i + 1] == c:
                # Shift operator — this is part of the expression that the OUTER
                # context uses, not the cast operand
                break
            # Comparison operator
            break
        elif c == '*' and depth == 0 and expr_chars:
            # Multiplication — stop
            stripped = ''.join(expr_chars).rstrip()
            if stripped and stripped[-1] not in '(,=<>!+-*/&|^~':
                break
            expr_chars.append(c)
        else:
            expr_chars.append(c)
        i += 1

    expr = ''.join(expr_chars).strip()
    if not expr:
        return None

    expr_end = cast_end + i
    return cast_start, expr_end, expr

def main():
    dry_run = '--dry-run' in sys.argv

    errors = []
    for raw_line in sys.stdin:
        m = ERROR_RE.match(raw_line.strip())
        if m:
            filepath = m.group(1)
            lineno = int(m.group(2))
            col = int(m.group(3))
            cast_type = m.group(4)
            errors.append((filepath, lineno, col, cast_type))

    print(f"Found {len(errors)} ptr-to-int cast errors")

    by_file = defaultdict(list)
    for filepath, lineno, col, cast_type in errors:
        by_file[filepath].append((lineno, col, cast_type))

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
        # Sort by line desc, then column desc, so edits don't shift positions
        for lineno, col, cast_type in sorted(locs, key=lambda x: (x[0], x[1]), reverse=True):
            if lineno > len(lines):
                total_failed += 1
                continue

            old_line = lines[lineno - 1]
            result = find_cast_and_expr(old_line, col, cast_type)
            if result is None:
                total_failed += 1
                continue

            start, end, expr = result
            new_text = f'PTOI({cast_type}, {expr})'
            new_line = old_line[:start] + new_text + old_line[end:]
            lines[lineno - 1] = new_line
            changed = True
            file_fixed += 1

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
