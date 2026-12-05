---
description: Run the trace-parity oracle (native vanilla vs PCSX-Redux) and investigate any divergence
---
1. `bash tools/harness/dev.sh parity $ARGUMENTS` (all scenarios, or the one named).
2. On divergence: take the first divergent tick from `trace_diff.py`, find which subsystem wrote the differing
   field (use the `re-researcher` subagent to locate writers in the decomp), add finer fields to
   `trace_fields.json` around it if needed, re-record both sides, and narrow down until the root cause is clear.
3. Fix the cause in the HAL/runtime (not by special-casing the trace). Record the cause in docs/FACTS.md.
4. Add a regression scenario if the bug could come back.
