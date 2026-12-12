# split.awk: os.c cut into one file a function, for os.lib (Makefile; OODOS 2.8: hw/future/shell-programs.md, section
# 4), so that a program links only the wrappers it calls. What is above the line "/* ---- the functions ---- */" (the
# #include and the osl_ declarations) begins every file; each function, with the comments before it, ends at a "}"
# alone on its line. Run as: awk -v out=DIR -f split.awk os.c; it writes DIR/f001.c and on.
BEGIN { head = ""; body = ""; n = 0; on = 0 }
!on {
    if ($0 == "/* ---- the functions ---- */") { on = 1; next }
    head = head $0 "\n"
    next
}
{
    body = body $0 "\n"
    if ($0 == "}") {
        n++
        f = sprintf("%s/f%03d.c", out, n)
        printf "%s%s", head, body > f
        close(f)
        body = ""
    }
}
END {
    if (!on || n == 0) { print "split.awk: no \"the functions\" line, or no function after it" > "/dev/stderr"; exit 1 }
}
