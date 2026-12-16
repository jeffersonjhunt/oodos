/* cards.c: CARDS, a command program (OODOS 2.10, oodos issue 32: the owner's choice of 2026-12-15, a command of its
 * own, VER unchanged; the User's Guide's chapter 3, sh-cards).
 *
 *   CARDS [-v]
 *
 * The cards fitted, a line each in module order, from OS_CARDS: the module, the card's name, its board's revision, its
 * firmware's version ("none" for a card with no firmware, or none it reports), and the features OODOS knows by name: a
 * protocol card's memory and protocol version, the USB card's Caps Lock. -v adds a line or two for each card with
 * firmware: its ID, its version as the card reports it (a protocol card's build too) and its feature bits as they
 * are, every bit, each a register card's named where OODOS knows it; the SD card's version, from its IDENTIFY sector
 * until its firmware has version registers, says so. The versions are shown, never decided by (oo-2's hw/design.md,
 * "A card's firmware version and features"). */
#include "cmd.h"

static char line[SH_LINE + 1];
static struct os_cards cb;

/* A card's name by its type, the ID's high nibble (the approved screens' words); 0 for a type CARDS doesn't know, which
 * is then named as the ROM names it. */
static const char *const tname[16] = { 0, 0, 0, 0, 0, "OO-AP", "Serial", "SD", "DMA", "Video", "Sound", "USB",
                                       "Disk II", "North bridge", "Console", 0 };

#define T_USB           0xBu    /* the USB card's type */
#define USB_CAPS        0x01u   /* its firmware's IO_FWFEAT bit 0: Caps Lock (oo-2's USB_FW_CAPS) */

static const char *name_of(const struct os_card *c)
{
    const char *n = tname[c->id >> 4];

    return n ? n : c->name;
}

static void hex(unsigned v, unsigned digits)
{
    while (digits--)
        outc("0123456789ABCDEF"[v >> (digits * 4u) & 15u]);
}

/* A register card's feature bit b's name, or 0 for one OODOS doesn't know. */
static const char *feat_name(const struct os_card *c, unsigned b)
{
    if ((c->id >> 4) == T_USB && (1u << b) == USB_CAPS)
        return "Caps Lock";
    return 0;
}

/* n in decimal at d; past its last digit. */
static char *dec(char *d, unsigned n)
{
    char t[5];
    unsigned i = 0;

    do
        t[i++] = (char)('0' + n % 10u);
    while ((n /= 10u) != 0);
    while (i)
        *d++ = t[--i];
    return d;
}

/* The firmware's version into buf (8 bytes), "1.0"; "none" without one. */
static const char *version(const struct os_card *c, char *buf)
{
    char *d;

    if (!(c->flags & CDF_FW))
        return "none";
    d = dec(buf, c->fw_major);
    *d++ = '.';
    *dec(d, c->fw_minor) = 0;
    return buf;
}

/* The memory, 64 KB units: "8 MB", or "192 KB" when it isn't whole megabytes. */
static void memory(unsigned units)
{
    unsigned long kb = (unsigned long)units * 64u;

    if (kb % 1024u == 0) {
        outu(kb / 1024u);
        out(" MB");
    } else {
        outu(kb);
        out(" KB");
    }
}

/* The Features column: a protocol card's memory and protocol version; a register card's features OODOS knows by
 * name. */
static void features(const struct os_card *c)
{
    unsigned b;
    int any = 0;

    if (c->flags & CDF_DP) {
        if (c->mem) {
            memory(c->mem);
            any = 1;
        }
        if (any)
            out(", ");
        out("protocol ");
        outu(c->proto);
        return;
    }
    if (!(c->flags & CDF_FWREG))
        return;
    for (b = 0; b < 8u; b++)
        if (c->features[0] & (1u << b) && feat_name(c, b)) {
            if (any)
                out(", ");
            out(feat_name(c, b));
            any = 1;
        }
}

/* Has the Features column anything to say? */
static int has_features(const struct os_card *c)
{
    unsigned b;

    if (c->flags & CDF_DP)
        return 1;
    if (c->flags & CDF_FWREG)
        for (b = 0; b < 8u; b++)
            if (c->features[0] & (1u << b) && feat_name(c, b))
                return 1;
    return 0;
}

/* The card's line. */
static void card_line(const struct os_card *c)
{
    char buf[8];

    out("  $");
    hex(c->module, 1);
    out("    ");
    outpad(name_of(c), 14);
    *dec(buf, c->board) = 0;
    outpad(buf, 7);
    if (has_features(c)) {
        outpad(version(c, buf), 10);
        features(c);
    } else
        out(version(c, buf));
    outnl();
}

#define INDENT  11u     /* -v's lines: the text after "$9 Video:  " */

/* -v's lines for a card with firmware. */
static void card_detail(const struct os_card *c)
{
    const char *n = name_of(c);
    char buf[8];
    unsigned w = 4u + slen(n), b, i;
    int any;

    if (!(c->flags & CDF_FW))
        return;
    outc('$');
    hex(c->module, 1);
    outc(' ');
    out(n);
    outc(':');
    do
        outc(' ');
    while (++w < INDENT);
    if (c->flags & CDF_IDENT) {
        out("firmware ");
        out(version(c, buf));
        out(" (from its IDENTIFY sector; version registers come");
        outnl();
        outpad("", INDENT);
        out("with its next firmware)");
        outnl();
        return;
    }
    out("ID $");
    hex(c->id, 2);
    out(", firmware ");
    out(version(c, buf));
    if (c->flags & CDF_DP) {
        out(" build ");
        outu(c->fw_build);
        out(", protocol ");
        outu(c->proto);
        if (c->mem) {
            out(", ");
            memory(c->mem);
        }
        outnl();
        outpad("", INDENT);
        out("features $");
        for (i = 0; i < 8u; i += 2u) {      /* four words, each its two bytes, the second high: bytes 0-1 first */
            if (i)
                outc(' ');
            hex(c->features[i + 1u], 2);
            hex(c->features[i], 2);
        }
        outnl();
        return;
    }
    out(", features $");
    hex(c->features[0], 2);
    if (c->features[0]) {
        out(" (");
        any = 0;
        for (b = 0; b < 8u; b++)
            if (c->features[0] & (1u << b)) {
                if (any)
                    out(", ");
                out("bit ");
                outu(b);
                if (feat_name(c, b)) {
                    outc(' ');
                    out(feat_name(c, b));
                }
                any = 1;
            }
        outc(')');
    }
    outnl();
}

int main(void)
{
    char *a = line;
    const char *w;
    unsigned e, n, i;
    int v = 0;

    scpy(line, proc_args(), sizeof line);
    while (*(w = word(&a))) {
        if (same(w, "-V"))
            v = 1;
        else {
            say_bad("CARDS: ", w, "? (-v)");
            oflush();
            return 0;
        }
    }
    if ((e = os_cards(&cb, &n)) != 0) {
        say_err("CARDS", 0, e);
        oflush();
        return 0;
    }
    out("Module  Card          Board  Firmware  Features");
    outnl();
    for (i = 0; i < cb.count; i++)
        card_line(&cb.e[i]);
    if (v)
        for (i = 0; i < cb.count; i++)
            card_detail(&cb.e[i]);
    outu(n);
    out(n == 1u ? " card" : " cards");
    outnl();
    oflush();
    return 0;
}
