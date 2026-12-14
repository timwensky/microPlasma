# Copyright (c) 2026 Tim Wensky
# SPDX-License-Identifier: MIT
"""
turns the protocols of run.sh into the Markdown tables of README.md

usage: python -B -I table.py <bench.txt> [<bench.txt> ...]

each bench.txt is the result of one run (run.sh hw 120, run.sh hw 80,
run.sh freertos 120, ...). a measurement becomes one row with min, mean and
max in cycles and the mean in microseconds, one column group per run; a
measurement a run does not have gets a dash. sizes become a table of their
own, one column per kernel. the tables go to standard output.
"""
import io
import re
import sys

TIMED = re.compile(r"^bench (\S+)\s+n=(\d+)\s+min=(\d+)\s+mean=(\d+)\s+max=(\d+)\s+cycles\s+(\d+)\s+(\d+)\s+(\d+) ns")
VALUE = re.compile(r"^bench (\S+)\s+(\d+) (\S+)\s*$")
CLOCK = re.compile(r"^bench clock (\d+) MHz, configuration (\S+?),?(?: kernel (\S+))?(?: |$)")

GROUPS = [
    ("switch",   "Task switch"),
    ("cycle",    "The whole round: a waiting task woken, the item taken, waiting again"),
    ("ready",    "Waking a less urgent task: no switch follows"),
    ("irq",      "Interrupts"),
    ("scaling",  "Scheduling with more ready priorities"),
    ("tick",     "Cost of a tick"),
    ("time",     "Periodic wake-ups: interval in cycles"),
    ("select",   "select()"),
    ("contention", "Locks with a waiting task"),
    ("heap",     "The heap: new and delete"),
    ("",         "Primitives and data transfer, without contention"),
]

DASH = "—"


def read(path):
    runs = {"clock": "?", "kernel": "microPlasma", "timed": {}, "values": {}}

    for line in io.open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip()
        match = CLOCK.match(line)
        if match:
            runs["clock"] = match.group(1)
            if match.group(3):
                runs["kernel"] = match.group(3)
            continue
        match = TIMED.match(line)
        if match:
            name = match.group(1)
            runs["timed"][name] = tuple(int(match.group(i)) for i in range(3, 9))
            continue
        match = VALUE.match(line)
        if match and not line.startswith("bench counter"):
            runs["values"].setdefault(match.group(1), (int(match.group(2)), match.group(3)))

    return runs


def group_of(name):
    prefix = name.split(".")[0]
    for key, _ in GROUPS:
        if key and prefix == key:
            return key
    return ""


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)

    sys.stdout.reconfigure(encoding="utf-8")

    runs = [read(path) for path in sys.argv[1:]]
    names = []
    for run in runs:
        for name in run["timed"]:
            if name not in names:
                names.append(name)

    # the kernel is named only where the runs are of more than one
    kernels = []
    for run in runs:
        if run["kernel"] not in kernels:
            kernels.append(run["kernel"])
    if len(kernels) > 1:
        labels = ["%s %s MHz" % (run["kernel"], run["clock"]) for run in runs]
    else:
        labels = ["%s MHz" % run["clock"] for run in runs]

    head = "| Measurement |" + "".join(" min | mean | max | mean µs |" for _ in runs)
    rule = "|---|" + "".join("---:|---:|---:|---:|" for _ in runs)

    for key, title in GROUPS:
        rows = [name for name in names if group_of(name) == key]
        if not rows:
            continue
        print("### %s\n" % title)
        print("Cycles (%s)\n" % " / ".join(labels))
        print(head)
        print(rule)
        for name in rows:
            cells = ""
            for run in runs:
                values = run["timed"].get(name)
                if values is None:
                    cells += " %s | %s | %s | %s |" % (DASH, DASH, DASH, DASH)
                else:
                    cells += " %d | %d | %d | %.2f |" % (values[0], values[1], values[2], values[4] / 1000.0)
            print("| `%s` |%s" % (name, cells))
        print()

    # sizes: the first run of each kernel, the base configuration
    first = []
    for kernel in kernels:
        first.append(next(run for run in runs if run["kernel"] == kernel))
    sizes = []
    for run in first:
        for name in run["values"]:
            if name not in sizes:
                sizes.append(name)
    if sizes:
        print("### Sizes (configuration base)\n")
        if len(first) > 1:
            print("| |" + "".join(" %s |" % run["kernel"] for run in first))
            print("|---|" + "".join("---:|" for _ in first))
        else:
            print("| | bytes |")
            print("|---|---:|")
        for name in sizes:
            cells = ""
            for run in first:
                value = run["values"].get(name)
                cells += " %s |" % (DASH if value is None else "%d" % value[0])
            print("| `%s` |%s" % (name, cells))
        print()


if __name__ == "__main__":
    main()
