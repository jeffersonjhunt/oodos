# Template: a command of the OODOS 2.x shell

One entry for each command of the 2.x shell, each line of the tables in
[`oodos2/shell/cmds.c`](../../oodos2/shell/cmds.c) between its `built-ins:` and `(end of the built-ins)` comments
and (from OODOS 2.8, the commands that are programs, in `oodos2/cmds`) its `programs:` and `(end of the programs)`, in
the [OODOS 2.x User's Guide](../oodos2-users-guide/README.md)'s
[chapter 3](../oodos2-users-guide/03-commands.md), in alphabetical order. Copy the block below. The headings are
fixed, in this order: `check_docs.py` fails an entry that leaves one out, renames one or moves one. Only
**Examples** may be left out. 1.x's commands have [utility.md](utility.md); this one is 2.x's own (stage S8).

- **The anchor** is `sh-` and the name in lower case (`sh-dir`), on its own line just before the heading.
- **The heading** is `### NAME: what it does`.
- **Forms:** each form of the command line, one a line in a code block, `[]` around what may be left out.
- **Output:** what it says, laid out as it says it; "Nothing." if it says nothing when it works.
- **Errors:** each message, and what causes it.
- **Since:** the release that brought the command, `OODOS 2.n` (`OODOS 2.0` for everything 2.0 froze).
- **Status:** `**built**` or `**proposed**`.
- **Examples** (optional): a session, as typed and as answered.

```markdown
<a id="sh-name"></a>
### NAME: what it does

#### Forms

#### Output

#### Errors

#### Since

#### Status

#### Examples <!-- optional -->
```
