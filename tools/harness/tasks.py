#!/usr/bin/env python3
"""Task board for the port. Task cards live in tasks/P*.md as level-3 headings:

    ### T14 - Software GTE
    Status: todo | doing | blocked | review | done
    Depends: T10, T12
    ...

    python3 tools/harness/tasks.py            # board summary + the next ready tasks
    python3 tools/harness/tasks.py next       # just the first ready task id and title
    python3 tools/harness/tasks.py show T14   # print one card
    python3 tools/harness/tasks.py set T14 doing
    python3 tools/harness/tasks.py check      # validate ids, dependencies, statuses (CI / hooks)
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TASK_GLOB = os.path.join(ROOT, "tasks", "P*.md")
STATUSES = ("todo", "doing", "blocked", "review", "done")
RE_HEAD = re.compile(r"^### (T\d+[a-z]?) [-–—:] (.+)$")


def load():
    tasks = {}
    order = []
    for path in sorted(glob.glob(TASK_GLOB)):
        with open(path) as fh:
            lines = fh.read().split("\n")
        cur = None
        for i, line in enumerate(lines):
            m = RE_HEAD.match(line)
            if m:
                cur = {"id": m.group(1), "title": m.group(2).strip(), "file": path, "line": i,
                       "status": None, "depends": [], "body": [line]}
                if cur["id"] in tasks:
                    sys.exit("duplicate task id %s in %s" % (cur["id"], path))
                tasks[cur["id"]] = cur
                order.append(cur["id"])
                continue
            if line.startswith("## ") or line.startswith("# "):
                cur = None
                continue
            if cur is None:
                continue
            cur["body"].append(line)
            if line.startswith("Status:") and cur["status"] is None:
                cur["status"] = line.split(":", 1)[1].strip().split()[0].lower()
            elif line.startswith("Depends:"):
                deps = line.split(":", 1)[1]
                cur["depends"] = re.findall(r"T\d+[a-z]?", deps)
    return tasks, order


def ready(tasks, order):
    out = []
    for tid in order:
        t = tasks[tid]
        if t["status"] != "todo":
            continue
        if all(tasks.get(d, {}).get("status") == "done" for d in t["depends"]):
            out.append(tid)
    return out


def cmd_check(tasks, order):
    errs = []
    for tid in order:
        t = tasks[tid]
        if t["status"] not in STATUSES:
            errs.append("%s: bad status %r" % (tid, t["status"]))
        for d in t["depends"]:
            if d not in tasks:
                errs.append("%s: depends on unknown %s" % (tid, d))
        body = "\n".join(t["body"])
        for need in ("Acceptance", "Verify"):
            if need not in body:
                errs.append("%s: card has no %s section" % (tid, need))
    # cycles
    seen, stack = set(), set()

    def visit(n):
        if n in stack:
            errs.append("dependency cycle through %s" % n)
            return
        if n in seen or n not in tasks:
            return
        stack.add(n)
        for d in tasks[n]["depends"]:
            visit(d)
        stack.discard(n)
        seen.add(n)
    for tid in order:
        visit(tid)
    for e in errs:
        print("ERROR", e)
    print("%d tasks, %d errors" % (len(order), len(errs)))
    return 1 if errs else 0


def cmd_set(tasks, tid, status):
    if status not in STATUSES:
        sys.exit("status must be one of %s" % ", ".join(STATUSES))
    t = tasks.get(tid) or sys.exit("no task %s" % tid)
    with open(t["file"]) as fh:
        lines = fh.read().split("\n")
    for i in range(t["line"] + 1, len(lines)):
        if lines[i].startswith("Status:"):
            lines[i] = "Status: " + status
            break
        if RE_HEAD.match(lines[i]):
            sys.exit("%s has no Status: line" % tid)
    with open(t["file"], "w") as fh:
        fh.write("\n".join(lines))
    print("%s -> %s" % (tid, status))


def main():
    tasks, order = load()
    args = sys.argv[1:]
    if not args:
        counts = {s: 0 for s in STATUSES}
        for t in tasks.values():
            counts[t["status"]] = counts.get(t["status"], 0) + 1
        print("tasks: " + "  ".join("%s %d" % (s, counts.get(s, 0)) for s in STATUSES))
        doing = [t for t in order if tasks[t]["status"] in ("doing", "review", "blocked")]
        for tid in doing:
            print("  [%s] %s %s" % (tasks[tid]["status"], tid, tasks[tid]["title"]))
        print("ready:")
        for tid in ready(tasks, order)[:8]:
            print("  %s %s" % (tid, tasks[tid]["title"]))
        return 0
    if args[0] == "next":
        r = ready(tasks, order)
        print("%s %s" % (r[0], tasks[r[0]]["title"]) if r else "nothing ready")
        return 0
    if args[0] == "show" and len(args) == 2:
        t = tasks.get(args[1]) or sys.exit("no task %s" % args[1])
        print("\n".join(t["body"]).rstrip())
        return 0
    if args[0] == "set" and len(args) == 3:
        cmd_set(tasks, args[1], args[2])
        return 0
    if args[0] == "check":
        return cmd_check(tasks, order)
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
