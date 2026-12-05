# Template: an OODOS 2.x function

One entry for each function number in [`oodos2/include/os.inc`](../../oodos2/include/os.inc) (between its
`; --- functions` and `; (end of the functions)` lines), in the OODOS 2.x Programmer's Guide's
[chapter 3](../oodos2-programmers-guide/03-function-reference.md), in number order. Copy the block below. The
headings are fixed, in this order: `check_docs.py` fails an entry that leaves one out, renames one or moves one.
1.x's template for BDOS functions is [function.md](function.md); this one is 2.x's own (stage S4).

- **The anchor** is `os-` and the number in four lowercase hex digits, on its own line just before the heading:
  `os-0103`.
- **The heading** is `### $XXXX NAME: what it does`: the number in hex, os.inc's name for it, and a few words.
- **Entry** and **Exit** give every register the call reads or sets, as the
  [calling convention](../oodos2-programmers-guide/01-the-system-call.md) has them: the function in X, A, Y; carry,
  A, X back. Say "not kept" for a register the call may change and says nothing about.
- **Errors** are the `E_` codes it can return with carry set, or "None."
- **Side effects:** what else changes: the console, memory, the running program.
- **C:** the wrapper in [`os.h`](../../oodos2/include/os.h) that makes the call, and what it returns.
- **Since:** the release that brought the function, `OODOS 2.n` (`OODOS 2.0` for everything 2.0 froze); an addition
  to it later says its own release after (`; FLAG_X OODOS 2.1`). A proposed function has "Not yet."
- **Status:** `**built**` (in the kernel and tested) or `**proposed**` (specified, not built).

```markdown
<a id="os-XXXX"></a>
### $XXXX NAME: what it does

#### Entry

#### Exit

#### Errors

#### Side effects

#### C

#### Since

#### Status
```
