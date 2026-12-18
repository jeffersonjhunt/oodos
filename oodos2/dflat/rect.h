/* ----------- rect.h ------------ */
#ifndef RECT_H
#define RECT_H

#ifdef OODOS2
/* (the OO-2's port) oocc passes and returns a struct of at most 4 bytes by
   value, and D-Flat passes RECTs so: a coordinate in a byte. (oodos#136) An
   unsigned one, 0 to 255, which holds the screen at its largest (DFP_MAXCOLS
   by DFP_MAXROWS, 200 by 100): a signed one stopped at 127, so at 160
   columns a right edge went negative, and a frame's width with it. No
   coordinate is kept below 0 or past RECT_MAX (RectCoord, and a window
   moved is kept from reaching past it, normal.c), so a shadow's one more is
   still a coordinate; RECT_NONE is subRectangle's none, D-Flat's -1 */
typedef unsigned char RECTCOORD;
#define RECT_NONE 255
#define RECT_MAX  253
int RectCoord(int);
#else
typedef int RECTCOORD;
#define RECT_NONE (-1)
#define RectCoord(v) (v)
#endif
typedef struct    {
    RECTCOORD lf,tp,rt,bt;
} RECT;
#define within(p,v1,v2)   ((p)>=(v1)&&(p)<=(v2))
#define RectTop(r)        (r.tp)
#define RectBottom(r)     (r.bt)
#define RectLeft(r)       (r.lf)
#define RectRight(r)      (r.rt)
#define InsideRect(x,y,r) (within((x),RectLeft(r),RectRight(r))\
                               &&                              \
                          within((y),RectTop(r),RectBottom(r)))
#define ValidRect(r)      (RectRight(r) || RectLeft(r) || \
                           RectTop(r) || RectBottom(r))
#define RectWidth(r)      (RectRight(r)-RectLeft(r)+1)
#define RectHeight(r)     (RectBottom(r)-RectTop(r)+1)
RECT subRectangle(RECT, RECT);
RECT ClientRect(void *);
RECT RelativeWindowRect(void *, RECT);
RECT ClipRectangle(void *, RECT);
#endif
