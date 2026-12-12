/* tree.h: files and folders copied (tree.c) and deleted (deltree.c) whole (OODOS 2.8: hw/future/shell-programs.md, section 4), for COPY,
 * MOVE and DELETE. A copy takes everything that goes with a file or folder: its type and creator, its flags (a
 * bundle's among them), its dates, its Finder information and its attribute stream, as `oofs cp` does; to a volume
 * that can't keep them (a CP/M volume) they are dropped without a word. Each error is said as "ME: PATH: word". */
#ifndef OODOS2_TREE_H
#define OODOS2_TREE_H

#include "files.h"

extern unsigned long t_files, t_bytes;  /* the files copied and their bytes, counted up */
extern int t_quiet;                     /* no "n bytes copied to PATH" for each file */
extern char buf[4096];                  /* a file's bytes, copied through */

unsigned copy_file(const char *from, const char *to);  /* a file (from must be one): 0 or the error (said) */
unsigned copy_tree(const char *from, const char *to);  /* a folder and everything in it: to made, or added to if it
                                                          is a folder; stops at the first error (said) */
unsigned delete_tree(const char *path); /* a file, or a folder and everything in it; an entry that can't be is said
                                           and left, and the rest go: 0, or the first error */
void count_tree(const char *path, unsigned long *files, unsigned long *folders);  /* what a folder holds, all down */

#endif
