"""check.py: stage S9's look at CP/M images by cpmtools (hw/future/s9-cpm.md, "The tests"), after the OO-2 wrote them.

It runs in oodos-cpmtools:dev (tools/toolchain/build.sh cpmtools OUT check.py list.txt IMAGE...), in /work with
cpmtools's diskdefs and oodos/diskdefs's in ./diskdefs and the files in in/. list.txt is lines of "IMAGE FORMAT".
For each image it writes to out/report.txt what cpmtools makes of it:

    image NAME fsck=CODE                    fsck.cpm -n's exit status (0 clean)
    file NAME USER FILE len=L hash=H attr=A upd=U cre=C
                                            each file as cpmls -l (its exact length) and cpmls -F (its attributes, a
                                            string of 1234RSA, '-' none; its update and creation stamps, "-" none)
                                            list it, and its bytes as cpmcp copies them out: hashed as progs/fstest.c
                                            hashes (h = 33h + b, 16 bits)

fsck.cpm's and cpmls's own words go to the run's log. Nothing here reads the image itself: what it says is
cpmtools's.
"""
import re
import subprocess


def run(args):
    p = subprocess.run(args, capture_output=True, text=True, check=False)
    print("$", " ".join(args))
    print(p.stdout, end="")
    print(p.stderr, end="")
    return p


def lengths(fmt, img):
    """{(user, NAME): length} from cpmls -l."""
    out, user = {}, None
    for line in run(["cpmls", "-f", fmt, "-l", img]).stdout.splitlines():
        m = re.match(r"^(\d+):$", line)
        if m:
            user = int(m.group(1))
            continue
        w = line.split()
        if user is not None and len(w) >= 3 and w[0][0] in "-dr":
            out[(user, w[-1].upper())] = int(w[1])
    return out


def attributes(fmt, img):
    """{(user, NAME): (attrs, update, create)} from cpmls -F, its columns found by its line of dashes."""
    out, user, spans = {}, None, None
    for line in run(["cpmls", "-f", fmt, "-F", img]).stdout.splitlines():
        m = re.match(r"^Directory For Drive \w:\s+User\s+(\d+)", line)
        if m:
            user, spans = int(m.group(1)), None
            continue
        if line.startswith("----"):
            spans = [(m.start(), m.end()) for m in re.finditer(r"-+", line)]
            continue
        if user is None or spans is None or not line.strip() or line.startswith("Total"):
            continue
        col = [line[a:b] for a, b in spans]
        name, ext = col[0][:8].strip(), col[0][9:12].strip()
        attrs = "".join(c for c in "1234RSA" if c in col[3]) or "-"
        upd = col[5].strip() if len(col) > 5 else ""
        cre = col[6].strip() if len(col) > 6 else ""
        out[(user, name + ("." + ext if ext else ""))] = (attrs, upd or "-", cre or "-")
    return out


def main():
    lines = []
    for spec in open("in/list.txt").read().split("\n"):
        if not spec.strip():
            continue
        name, fmt = spec.split()
        img = "in/" + name
        code = run(["fsck.cpm", "-f", fmt, "-n", img]).returncode
        lines.append(f"image {name} fsck={code}")
        lens, attrs = lengths(fmt, img), attributes(fmt, img)
        for (user, f), n in sorted(lens.items()):
            p = run(["cpmcp", "-f", fmt, img, f"{user}:{f}", "copied"])
            if p.returncode:
                lines.append(f"file {name} {user} {f} copy={p.returncode}")
                continue
            h = 0
            for b in open("copied", "rb").read():
                h = (h * 33 + b) & 0xFFFF
            a, u, c = attrs.get((user, f), ("?", "?", "?"))
            lines.append(f"file {name} {user} {f} len={n} hash={h} attr={a} upd={u.replace(' ', '_')} "
                         f"cre={c.replace(' ', '_')}")
    open("out/report.txt", "w").write("\n".join(lines) + "\n")


main()
