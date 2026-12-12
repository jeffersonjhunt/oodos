/**
 * @file undo_host.h
 * @brief What oodos2/dflat/undo.c, the edit box's log of changes (hw/future/undo.md), takes from D-Flat's dflat.h, for
 * test_oo2_dflat's test of the log on the host: a window with only the edit box's fields that undo.c reads and
 * writes, and D-Flat's calls it makes (the test gives BuildTextPointers, TextLineNumber and beep).
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 */
#ifndef UNDO_HOST_H
#define UNDO_HOST_H

#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int BOOL;
#define TRUE 1
#define FALSE 0

typedef struct window
{
    unsigned char *text;  /* the text, '\0' ended */
    unsigned textlen;     /* its buffer's length less 2, as the edit box keeps it */
    int wlines, wtop, wleft;
    unsigned *TextPointers;
    int CurrLine, CurrCol, WndRow;
    int BlkBegLine, BlkBegCol, BlkEndLine, BlkEndCol;
    BOOL TextChanged;
    BOOL multiline;
    int height, width;    /* ClientHeight's, ClientWidth's */
    void *undo;
} *WINDOW;

#define isMultiLine(w) ((w)->multiline)
#define ClientHeight(w) ((w)->height)
#define ClientWidth(w) ((w)->width)
#define TextLine(wnd, sel) ((wnd)->text + *(((wnd)->TextPointers) + (sel)))
#define ClearTextBlock(wnd) (wnd)->BlkBegLine = (wnd)->BlkEndLine = (wnd)->BlkBegCol = (wnd)->BlkEndCol = 0;
#define DFrealloc realloc
#define DFcalloc calloc
#define DFmalloc malloc

void BuildTextPointers(WINDOW);
int TextLineNumber(WINDOW, char *);
void beep(void);

enum { UK_TYPE, UK_OVER, UK_DEL, UK_BACK, UK_OTHER, UK_AUX };
extern unsigned UndoSerial;
void UndoChange(WINDOW, unsigned, unsigned, unsigned, int);
void UndoKey(WINDOW, unsigned, int, BOOL);
void UndoBreak(WINDOW);
void UndoClear(WINDOW);
BOOL CanUndo(WINDOW);
BOOL CanRedo(WINDOW);
BOOL UndoStep(WINDOW);
BOOL RedoStep(WINDOW);
void UndoSetText(WINDOW, char *);
void UndoHold(WINDOW);
void UndoHeld(WINDOW);

/* (hw/future/dflat-compare.md) compare.c's, which undo.c tells of each change (host/compare_host.h) */
extern BOOL CompareOn;
void CompareTouched(WINDOW, unsigned, unsigned, unsigned);
void CompareCleared(WINDOW);

#ifdef __cplusplus
}
#endif

#endif
