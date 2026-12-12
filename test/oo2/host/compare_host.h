/**
 * @file compare_host.h
 * @brief What oodos2/dflat/compare.c's matching (hw/future/dflat-compare.md) takes from D-Flat's dflat.h, for
 * test_oo2_dflat's test of it on the host: undo_host.h's window (its text, its line table and its line count are all
 * compare.c reads), the choices, and the calls the test makes in place of the Compare dialog and the windows.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 */
#ifndef COMPARE_HOST_H
#define COMPARE_HOST_H

#include "undo_host.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CF_BLANKS 1 /* blanks left out when lines are compared */
#define CF_CASE 2   /* case left out */
#define CF_KEY 4    /* matched by the program's key first */
#define CF_SKIPKEY 8 /* by text, the key's characters left out */
#define CK_NONE 0xFFFFU /* a line without a key */

BOOL CompareStart(WINDOW, WINDOW, unsigned); /* two texts matched whole: FALSE if they can't be */
void CompareStop(void);
int CompareSync(void);           /* after changes (undo.c's calls): 1 if the differences changed, 0 not, -1 failed */
void CompareKeyed(unsigned (*)(const char *, unsigned *), const char *); /* the program's key for a line */
unsigned CompareCount(void);     /* the differences */
void CompareDiff(unsigned, unsigned *, unsigned *, unsigned *, unsigned *); /* one: the first's lines, the second's */

#ifdef __cplusplus
}
#endif

#endif
