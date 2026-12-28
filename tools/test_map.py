"""What a branch's changes choose to run, by tools/test-map.txt (`tools/check.sh changed` runs it).

    python3 -I tools/test_map.py select [BASE]   # the choice for what differs from BASE's merge base (origin/main)
    python3 -I tools/test_map.py names NAME...   # the choice these names make (`tools/check.sh NAME...`)
    python3 -I tools/test_map.py check           # every tracked path has a rule, and every rule's names exist

select prints each changed path and its choice on stderr, and on stdout three lines: `steps ...`, `suites ...`
(test/oo2's suites, by their ctest names; a suite in shares, NAME_1of4 and so on, by NAME) and `names ...`, the same
choice as the words `names` takes. It compares the working tree, untracked files too, with the merge base. Exits 1
on a changed path with no rule.

names takes a step (STEPS, below), a suite without its oo2_, `core` (the map's @core), `all` (every suite: its @all)
and `none`, and prints the first two lines. It reads no history. A name it does not know is an error, exit 1: nothing
is printed on stdout.
"""
import fnmatch
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAP, CMAKE = "tools/test-map.txt", "test/oo2/CMakeLists.txt"
STEPS = {"build", "sys", "model", "os-layout", "read816", "fonts", "help", "docs-tests", "oo1-tests"}
SUITE = re.compile(r"^(?:oo2_progtest\(|add_test\(NAME )(oo2_\w+)", re.M)
CORE = {"oo2_boot", "oo2_call", "oo2_shell"}
# The lines every kernel branch changes: a change to these alone is a new build number.
BUILD_LINE = {"oodos2/kernel/kernel.inc": r"OS_BUILD\s*=", "test/oo2/kernel_rig.h": r'\s*const std::string TITLE = "OODOS '}


def git(*args):
    return subprocess.run(["git", "-c", "safe.directory=*", "-C", ROOT, *args], capture_output=True, text=True,
                          check=True).stdout


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def rules():
    return [(line.split()[0], line.split()[1:]) for line in read(MAP).splitlines()
            if line.strip() and not line.startswith("#")]


def rule_for(path, table):
    for pat, choice in table:
        if path.startswith(pat) if pat.endswith("/") else fnmatch.fnmatchcase(path, pat):
            return choice
    return None


def suites():
    return sorted(SUITE.findall(read(CMAKE)))


def by_lines(path, base):
    """`lines`: the choice for a file every branch touches, from the lines that changed."""
    diff = git("diff", "-U0", base, "--", path)
    if path in BUILD_LINE:
        changed = [x[1:] for x in diff.splitlines() if x[:1] in "+-" and x[:3] not in ("+++", "---")]
        return ["@core"] if changed and all(re.match(BUILD_LINE[path], x) for x in changed) else ["@all"]
    # CMakeLists.txt: each changed line's command must be about one suite (oo2_progtest, test_oo2_NAME in it, or
    # OOBASIC_PIN's).
    new, old, chosen = read(path).splitlines(), git("show", f"{base}:{path}").splitlines(), set()
    for a, an, b, bn in re.findall(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", diff, re.M):
        for lines, start, count in (old, a, an), (new, b, bn):
            for k in range(int(start) - 1, int(start) - 1 + int(count or 1)):
                if not lines[k].strip() or lines[k].startswith("#"):
                    continue
                if lines[k].startswith("set(OOBASIC_PIN "):
                    chosen.add("oo2_basic")
                    continue
                while k > 0 and not re.match(r"\w+\(", lines[k]):
                    k -= 1
                end = k + 1
                while end < len(lines) and re.match(r"\s+\S", lines[end]):
                    end += 1
                found = re.findall(r"^oo2_progtest\((oo2_\w+)|\btest_(oo2_\w+)", "\n".join(lines[k:end]))
                if not found:
                    return ["@all"]
                chosen.update(x or y for x, y in found)
    return sorted(x[4:] for x in chosen if x in suites()) or ["none"]


def expand(names, path, base):
    every = suites()
    steps, chosen = set(), set()
    for n in names:
        if n == "none":
            continue
        elif n in STEPS:
            steps.add(n)
        elif n == "lines":
            s, c = expand(by_lines(path, base), path, base)
            steps |= s
            chosen |= c
        elif n == "@all":
            chosen.update(every)
        elif n == "@core":
            chosen |= CORE
        else:
            s = re.match(r"test_(oo2_\w+)\.cpp$", os.path.basename(path)).group(1) if n == "self" else "oo2_" + n
            if s in every:
                chosen.add(s)
            elif n != "self":
                sys.exit(f"test_map: {MAP}: {n} is no step or suite")
            # (self with no suite: a test taken out)
    return steps, chosen


def select(base):
    table = rules()
    base = git("merge-base", base, "HEAD").strip()
    paths = set(git("diff", "--name-only", "--no-renames", base).splitlines())
    paths |= set(git("ls-files", "--others", "--exclude-standard").splitlines())
    steps, chosen, bad = set(), set(), []
    for p in sorted(paths):
        names = rule_for(p, table)
        gone = not os.path.exists(os.path.join(ROOT, p))
        if names is None and gone:
            names = ["none"]
        if names is None:
            bad.append(p)
            continue
        if "lines" in names and gone:
            names = ["@all"]
        s, c = expand(names, p, base)
        print(f"  {p}: {' '.join(names)}", file=sys.stderr)
        steps |= s
        chosen |= c
    if bad:
        sys.exit(f"test_map: no rule in {MAP} for: {' '.join(bad)}")
    if not paths:
        sys.exit("test_map: nothing differs from the base")
    print("steps", *sorted(steps))
    print("suites", *sorted(chosen))
    words = sorted(steps) + (["all"] if chosen == set(suites()) else sorted(x[4:] for x in chosen))
    print("names", *(words or ["none"]))


def names(words):
    every = suites()
    steps, chosen, bad = set(), set(), []
    for w in words:
        if w in STEPS:
            steps.add(w)
        elif w == "all":
            chosen.update(every)
        elif w == "core":
            chosen |= CORE
        elif "oo2_" + w in every:
            chosen.add("oo2_" + w)
        elif w != "none":
            bad.append(w)
    if bad:
        sys.exit(f"test_map: no step or suite is named: {' '.join(bad)} (the steps: {' '.join(sorted(STEPS))}; "
                 f"the suites: {' '.join(x[4:] for x in every)}; and core, all, none)")
    print("steps", *sorted(steps))
    print("suites", *sorted(chosen))


def check():
    table, bad = rules(), []
    for p in git("ls-files").splitlines():
        if rule_for(p, table) is None:
            bad.append(f"no rule for {p}")
    known = STEPS | {"none", "self", "lines", "@all", "@core"} | {x[4:] for x in suites()}
    bad += [f"{pat}: {n} is no step or suite" for pat, names in table for n in names if n not in known]
    if not suites():
        bad.append(f"no suites found in {CMAKE}")
    for b in bad:
        print(f"test_map: {b}")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    if sys.argv[1:2] == ["select"] and len(sys.argv) <= 3:
        select(sys.argv[2] if len(sys.argv) == 3 else "origin/main")
    elif sys.argv[1:2] == ["names"] and len(sys.argv) > 2:
        names(sys.argv[2:])
    elif sys.argv[1:] == ["check"]:
        check()
    else:
        sys.exit(__doc__)
