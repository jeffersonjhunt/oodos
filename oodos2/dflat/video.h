/* ---------------- video.h ----------------- */

#ifndef VIDEO_H
#define VIDEO_H

#include "rect.h"

void getvideo(RECT, void far *);
void storevideo(RECT, void far *);
extern unsigned video_mode;
extern unsigned video_page;
void wputch(WINDOW, int, int, int);
unsigned int GetVideoChar(int, int);
void PutVideoChar(int, int, int);
void get_videomode(void);
void wputs(WINDOW, void *, int, int);
void scroll_window(WINDOW, RECT, int);

#define clr(fg,bg) ((fg)|((bg)<<4))
#ifdef OODOS2
/* (the OO-2's port, oodos#126) the row's offset from the port's table: the
   screen's width is read at run time, and a multiply for each cell was a
   good part of a frame's move */
#define vad(x,y) DFP_VAD(x,y)
#else
#define vad(x,y) ((y)*(SCREENWIDTH*2)+(x)*2)
#endif
#define ismono() (video_mode == 7)
#define istext() (video_mode < 4)
#define videochar(x,y) (GetVideoChar(x,y) & 255)

#endif
