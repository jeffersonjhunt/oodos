# OODOS 2.x User's Guide

For whoever types at OODOS 2.x's prompt on the OO-2: what the machine does when it starts, the volumes and paths,
the commands of OOShell, the shell, and how a card is made. OODOS 1.x's [User's Guide](../oodos-users-guide/README.md), for the
OO-1's `A>`, is beside this one and unchanged; nothing in it applies here.

**The reference for what OODOS 2.0 froze** of the shell ([docs/oodos2-freeze.md](../oodos2-freeze.md)):
its commands, their forms and switches, the search path, Startup's format, the line's keys and Break, the card's
files and the names. From 2.0 they only grow; what the shell says in words may change, its error numbers don't. The
design record is [hw/future/s8-shell.md](https://github.com/jeffersonjhunt/oodos/blob/a6404e9b7d788962a1b49dbe3af94ade737aaff6/hw/future/s8-shell.md).
A program's side, the calls the shell makes, is the [OODOS 2.x Programmer's Guide](../oodos2-programmers-guide/README.md).

| Chapter | What |
|---|---|
| [1. Starting](01-starting.md) | the card, the boot, the prompt, typing a line, Break, and what happens when there is no shell |
| [2. Volumes and programs](02-volumes-and-programs.md) | volumes and paths, the current folder, programs and bundles by name, how a program ended, Startup, the environment, errors |
| [3. Commands](03-commands.md) | an entry for each of the shell's commands, built in or programs |
| [4. Making a card](04-making-a-card.md) | the card's files, building one, adding commands and volumes |
| [5. OOBASIC](05-oobasic.md) | starting it, files, the screen, sound and the devices, and what differs from a PC's and the OO-1's |
| [6. EDIT](06-edit.md) | the text editor: starting it, its switches, menus, the clipboard, saving, and where its settings are kept |
| [7. BASIC, the IDE](07-basic.md) | writing OOBASIC programs: starting it, several programs, running with F5, the line tools, editing, arranging and comparing windows, options, the OODOS shell, the ASCII table, and its help |

The conventions are the 1.x books' ([docs/README.md](../README.md#conventions)). What you type is shown as it is
typed; the shell takes a command's name in either case, and OOFS's names in either case too. Keys are named as
^T (Ctrl and T); **Break** is the USB keyboard's Pause/Break key.
