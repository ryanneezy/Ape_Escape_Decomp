---
description: Independent review of the current task by fresh-context subagents before it can be marked done
---
1. Identify the task in `doing`/`review` and collect: the card text, `git diff` since the task's first commit,
   and the latest /verify output from the Log.
2. Launch the `reviewer` subagent with those (do not summarise away details).
3. If the task touched `src/`, `include/`, the memory model, save states, the game thread or interpolation, also
   launch `match-guardian`.
4. Put both verdicts into the card's Log. If there are blocking findings, fix them and run /verify again.
5. Only when the reviewers pass (or each objection is answered in the Log): `python3 tools/harness/tasks.py set <id> done`,
   then commit.
