---
description: Run the current task's Verify block plus the standing guards, and report honestly
---
1. Find the task in `doing` (`python3 tools/harness/tasks.py`). Run every command in its Verify block exactly.
2. Always also run, if the task touched `src/` or `include/`: `bash tools/harness/check_ps1_match.sh all`;
   and `python3 tools/harness/hazard_scan.py --baseline docs/hazards.baseline.json`;
   and, once T17 is done, `bash tools/harness/dev.sh parity`.
3. Go through the Acceptance checklist item by item and mark each [x] only with evidence (command output, numbers,
   file paths). Anything unproven stays [ ] with the reason.
4. Append the results to the card's Log. Report: passed items, failed items, skipped checks (e.g. exit 3 = no disc).
Never describe a skipped or failing check as passing.
