#!/usr/bin/env python3
"""Claude Code PostToolUse hook: guard rails after every file edit.

- Edits under src/ or include/: remind that the PS1 match must be re-checked (exit 2 shows stderr to Claude).
- Native-only file types written under src/ or include/: flag them (they belong in port/).
- Anything that looks disc-derived being written into git-tracked paths: flag it.
Exit 0 = silent. Never blocks a tool (PostToolUse runs after it); it only informs.
"""
import json
import os
import sys

try:
    data = json.load(sys.stdin)
except Exception:
    sys.exit(0)

path = (data.get("tool_input") or {}).get("file_path") or ""
root = os.environ.get("CLAUDE_PROJECT_DIR") or os.getcwd()
rel = os.path.relpath(path, root) if path else ""
msgs = []

if rel.startswith(("src/", "include/")):
    native_named = os.path.basename(rel).startswith("native_") and rel != "include/native_compat.h"
    if rel.endswith((".cpp", ".mm", ".m", ".swift", ".metal")) or native_named:
        msgs.append("%s is native-only code under src/ or include/: move it to port/ (CLAUDE.md rule 2)." % rel)
    else:
        msgs.append("Game code changed (%s). Keep the PS1 build byte-identical: run "
                    "`bash tools/harness/check_ps1_match.sh main` before you finish this step, "
                    "and `... all` before marking the task done." % rel)

lowered = rel.lower()
if any(s in lowered for s in ("orig/", "/asm/", ".bin", ".str", ".iki", ".vab", ".tim")) and not rel.startswith("build/"):
    msgs.append("%s may be disc-derived data. Game data must never be committed (CLAUDE.md rule 5); "
                "keep it under build/ or the app sandbox." % rel)

if msgs:
    sys.stderr.write("\n".join(msgs) + "\n")
    sys.exit(2)
sys.exit(0)
