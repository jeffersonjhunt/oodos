/* ------------- fontlist.c ------------- */

/* (the OO-2's port, OODOS 2.9, the font manager) Options, Display's Font
   list: the screen's font, chosen from the fonts installed in
   SYSTEM:/System/Fonts, each family's each cell (OODOS 2.12: the screen is
   the terminal's, its size the font's; one that would leave it smaller than
   80 x 30 is refused when chosen; oodos#131: on a video card that draws
   8x16 cells alone, only 8x16 fonts are listed). The first entry is the console's font, as
   it is now, marked "(console)": chosen, the program follows the console (FONT
   at the prompt changes it too); then the others, in name order. The program's choice, if it made one, is selected when the dialog
   opens. OK shows the font chosen at once (the port's dfp_font); a program
   saves the choice in its own options (EDIT's and Basic's OPTIONS.TXT, by
   dfp_fontname).

   Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's,
   public domain (NOTICE). */

#include "dflat.h"
#include "os.h"

#define FONTS    "SYSTEM:/System/Fonts"
#define MAXFONTS 48                     /* entries listed at most */
#define SPECLEN  (FNT_NAME_MAX + 8)     /* "Family WxH" and its 0 */

extern DBOX Display;

static char (*spec)[SPECLEN];           /* each entry's font, as dfp_font takes it ("" the console's) */
static int fonts;                       /* the entries */
static int chosen = -1;                 /* the entry chosen by OK */

static int upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* <0, 0 or >0 as a comes before, with or after b, letters in either case. */
static int cmpi(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) {
        a++;
        b++;
    }
    return upper((unsigned char)*a) - upper((unsigned char)*b);
}

/* "WxH" at the end of d. */
static void cell(char *d, unsigned w, unsigned h)
{
    sprintf(d + strlen(d), "%ux%u", w, h);
}

/* The console's font: its family (or path) and cell into fh. 0 if there is no
   font manager or no video card. */
static int console(struct fnt_held *fh)
{
    unsigned c, i;

    if (fnt_console(0xFFFFu, &c))
        return 0;
    for (i = 0; i < FNT_MAX; i++) {
        fh->len = sizeof *fh;
        fh->index = (uint16_t)i;
        if (fnt_held(fh))
            return 0;
        if (fh->font == c)
            return 1;
    }
    return 0;
}

/* "WxH.PSF" (either case): its cell into *w and *h, 1; else 0. */
static int psf_cell(const char *n, unsigned *w, unsigned *h)
{
    *w = *h = 0;
    while (*n >= '0' && *n <= '9')
        *w = *w * 10 + (unsigned)(*n++ - '0');
    if (*n != 'x' && *n != 'X')
        return 0;
    for (n++; *n >= '0' && *n <= '9'; n++)
        *h = *h * 10 + (unsigned)(*n - '0');
    return *w && *h && cmpi(n, ".PSF") == 0;
}

/* (oodos#131) 1 if the font spec ("Family WxH", or "Family", its 8x16) is
   one the screen can show: any, or on a card that draws 8x16 cells alone,
   an 8x16 one. */
static int shown(const char *s, int any)
{
    const char *sp = strrchr(s, ' ');
    unsigned w = 0, h = 0;

    if (any || sp == NULL || sp[1] < '1' || sp[1] > '9')
        return 1;
    for (++sp; *sp >= '0' && *sp <= '9'; sp++)
        w = w * 10 + (unsigned)(*sp - '0');
    if (*sp == 'x' || *sp == 'X')
        for (++sp; *sp >= '0' && *sp <= '9'; sp++)
            h = h * 10 + (unsigned)(*sp - '0');
    return !*sp && w == 8 && h == 16;
}

/* The entries made: the console's first (its words into the list box lb),
   then each other font, a family's each cell (2.12: any the terminal shows),
   in name order. */
static void fill(WINDOW lb)
{
    static struct fnt_held fh;
    static struct fs_info fe, fi;
    static char path[sizeof FONTS + FS_NAME_MAX + 2];
    static char words[SPECLEN + 12], cspec[SPECLEN];
    unsigned h, h2, w, ht;
    int n, sel = 0, any = dfp_anycell();
    const char *want = dfp_fontname();

    spec = DFcalloc(MAXFONTS, SPECLEN);
    fonts = 1;
    spec[0][0] = '\0';
    cspec[0] = '\0';
    if (console(&fh)) {
        strcpy(words, fh.name);
        if (!(fh.flags & FHF_PATH)) {
            strcat(words, " ");
            cell(words, fh.width, fh.height);
            strcpy(cspec, words);       /* (its family's cell, not listed again) */
        }
        strcat(words, " (console)");
    }
    else
        strcpy(words, "The console's");
    SendMessage(lb, ADDTEXT, (PARAM) words, 0);
    if (fs_open(FONTS, FSO_READ, &h) == 0) {
        for (;;) {
            memset(&fe, 0, sizeof fe);
            fe.len = sizeof fe;
            fe.handle = (uint16_t)h;
            if (fs_readdir(&fe))
                break;
            if (fe.kind != FSK_FOLDER || fe.name_length > FNT_NAME_MAX)
                continue;
            sprintf(path, FONTS "/%s", fe.name);
            if (fs_open(path, FSO_READ, &h2))
                continue;
            for (;;) {
                memset(&fi, 0, sizeof fi);
                fi.len = sizeof fi;
                fi.handle = (uint16_t)h2;
                if (fs_readdir(&fi))
                    break;
                if (fi.kind != FSK_FILE || !psf_cell(fi.name, &w, &ht) ||
                        fonts == MAXFONTS || (!any && (w != 8 || ht != 16)))
                    continue;
                sprintf(words, "%s %ux%u", fe.name, w, ht);
                if (cmpi(words, cspec) == 0)
                    continue;
                for (n = fonts; n > 1 && cmpi(spec[n - 1], words) > 0; n--)
                    strcpy(spec[n], spec[n - 1]);
                strcpy(spec[n], words);
                fonts++;
            }
            fs_close(h2);
        }
        fs_close(h);
    }
    for (n = 1; n < fonts; n++) {
        SendMessage(lb, ADDTEXT, (PARAM) spec[n], 0);
        if (*want && cmpi(spec[n], want) == 0)
            sel = n;
    }
    /* A choice that isn't listed (saved by hand, or its family's name only)
       is listed last, so that OK keeps it. */
    if (*want && sel == 0 && fonts < MAXFONTS && shown(want, any)) {
        strcpy(spec[fonts], want);
        SendMessage(lb, ADDTEXT, (PARAM) want, 0);
        sel = fonts++;
    }
    SendMessage(lb, LB_SETSELECTION, sel, 0);
}

/* The Display dialog's procedure: the list made as it opens, and the entry
   chosen taken at OK; Enter or a double click on the list is OK. */
int FontListProc(WINDOW wnd, MESSAGE msg, PARAM p1, PARAM p2)
{
    WINDOW lb;

    switch (msg)    {
        case INITIATE_DIALOG:
            chosen = -1;
            if ((lb = ControlWindow(&Display, ID_FONTLIST)) != NULL)    {
                fill(lb);
                /* (drawn here, not by a SHOW_WINDOW posted to it, as the
                   Windows dialog's list is: that leaves the keyboard lost
                   once the dialog closes, when the list never had the
                   focus) */
                SetScrollBars(lb);
                SendMessage(lb, PAINT, 0, 0);
            }
            break;
        case COMMAND:
            if ((int) p1 == ID_OK && (int) p2 == 0 &&
                    (lb = ControlWindow(&Display, ID_FONTLIST)) != NULL)
                chosen = (int) SendMessage(lb, LB_CURRENTSELECTION, 0, 0);
            else if ((int) p1 == ID_FONTLIST && (int) p2 == LB_CHOOSE)
                SendMessage(wnd, COMMAND, ID_OK, 0);
            break;
        default:
            break;
    }
    return DefaultWndProc(wnd, msg, p1, p2);
}

/* The dialog closed: by OK, the entry chosen shown, if it isn't what the
   screen shows already; the list let go. */
void FontListDone(BOOL ok)
{
    unsigned e;

    if (ok && spec != NULL && chosen >= 0 && chosen < fonts &&
            (chosen == 0 ? *dfp_fontname() != '\0' : cmpi(spec[chosen], dfp_fontname()) != 0) &&
            (e = dfp_font(spec[chosen])) != 0)
        ErrorMessage(e == E_BADFONT ? "That font's file is spoilt:\nit can't be shown" :
            e == E_NOTFOUND ? "That font isn't installed now" :
            e == E_BADARG && !dfp_anycell() ? "This video card shows\n8x16 fonts only" :
            e == E_BADARG ? "That font's cell leaves the screen\nsmaller than 80 x 30" : "That font can't be shown");
    if (spec != NULL)
        free(spec);
    spec = NULL;
    fonts = 0;
    chosen = -1;
}
