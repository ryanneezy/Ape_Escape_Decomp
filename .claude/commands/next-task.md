---
description: Pick up the next ready task card and start it properly
---
1. Run `python3 tools/harness/tasks.py` and `python3 tools/harness/tasks.py next`.
   If a task is already `doing` or `review`, continue that one instead (say so).
2. `python3 tools/harness/tasks.py show <id>` and read every doc and source file its Context names.
3. `python3 tools/harness/tasks.py set <id> doing`.
4. Write a short plan for this card (steps you will take, how you will prove each Acceptance item) into the card's
   Log with today's date. If the card is too big for one focused session, split it into lettered sub-cards first.
5. Start working. Follow CLAUDE.md hard rules. Commit at coherent steps with `<id>: ...` subjects.
$ARGUMENTS
