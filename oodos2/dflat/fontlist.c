/* ------------- fontlist.c ------------- */

/* (the OO-2's port, OODOS 2.9, the font manager) Options, Display's Font
   list: the screen's font, chosen from the fonts installed in
   SYSTEM:/System/Fonts that fill a text cell, 8x16 (a shorter one would leave
   a gap under each row of text). The first entry is the console's font, as it
   is now, marked "(console)": chosen, the program follows the console (FONT at
   the prompt changes it too); then each other family with an 8x16.PSF, in name
   order. The program's choice, if it made one, is selected when the dialog
   opens. OK shows the font chosen at once (the port's dfp_font); a program
   saves the choice in its own options (EDIT's and Basic's OPTIONS.TXT, by
   dfp_fontname).

   Copyright (c) 2026 Jefferson J. Hunt (MIT). D-Flat itself is Al Stevens's,
   public domain (NOTICE). */

#include "dflat.h"
#include "os.h"

#define FONTS    "SYSTEM:/System/Fonts"
#define MAXFONTS 32                     /* entries listed at most */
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

/* The entries made: the console's first (its words into the list box lb),
   then each other family with an 8x16.PSF, in name order. */
static void fill(WINDOW lb)
{
    static struct fnt_held fh;
    static struct fs_info fe, fi;
    static char path[sizeof FONTS + FS_NAME_MAX + 12];
    static char words[SPECLEN + 12];
    char *cname = NULL;
    unsigned h;
    int n, sel = 0;
    const char *want = dfp_fontname();

    spec = DFcalloc(MAXFONTS, SPECLEN);
    fonts = 1;
    spec[0][0] = '\0';
    if (console(&fh)) {
        strcpy(words, fh.name);
        if (!(fh.flags & FHF_PATH)) {
            cname = fh.name;
            if (fh.width != 8 || fh.height != 16) {
                strcat(words, " ");
                cell(words, fh.width, fh.height);
            }
        }
        strcat(words, " (console)");
    }
    else
        strcpy(words, "The console's");
    SendMessage(lb, ADDTEXT, (PARAM) words, 0);
    if (cname != NULL && (fh.width != 8 || fh.height != 16))
        cname = NULL;                   /* (its family's 8x16 is listed too) */
    if (fs_open(FONTS, FSO_READ, &h) == 0) {
        for (;;) {
            memset(&fe, 0, sizeof fe);
            fe.len = sizeof fe;
            fe.handle = (uint16_t)h;
            if (fs_readdir(&fe))
                break;
            if (fe.kind != FSK_FOLDER || fe.name_length > FNT_NAME_MAX ||
                    (cname != NULL && cmpi(fe.name, cname) == 0))
                continue;
            sprintf(path, FONTS "/%s/8x16.PSF", fe.name);
            memset(&fi, 0, sizeof fi);
            fi.len = sizeof fi;
            fi.path = path;
            if (fs_info(&fi) || fi.kind != FSK_FILE)
                continue;
            if (fonts == MAXFONTS)
                break;
            for (n = fonts; n > 1 && cmpi(spec[n - 1], fe.name) > 0; n--)
                strcpy(spec[n], spec[n - 1]);
            sprintf(spec[n], "%s 8x16", fe.name);
            fonts++;
        }
        fs_close(h);
    }
    for (n = 1; n < fonts; n++) {
        strcpy(words, spec[n]);
        words[strlen(words) - 5] = '\0';    /* (" 8x16": every one is) */
        SendMessage(lb, ADDTEXT, (PARAM) words, 0);
        if (*want && cmpi(spec[n], want) == 0)
            sel = n;
    }
    /* A choice that isn't listed (a size other than 8x16, saved by hand) is
       listed last, so that OK keeps it. */
    if (*want && sel == 0 && fonts < MAXFONTS) {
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
            e == E_NOTFOUND ? "That font isn't installed now" : "That font can't be shown");
    if (spec != NULL)
        free(spec);
    spec = NULL;
    fonts = 0;
    chosen = -1;
}
