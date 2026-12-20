/* apt.c: (OODOS 2.15, oodos issue 13) group $15's test program: a .816 the shell runs as APT, which takes the OO-AP
 * through os.h's ap_ wrappers and drives its scalar registers as a holder does, for test_oo2_ooap.
 *
 * With no arguments it says where its mailbox is ("apt: at go=XXXXXX ...", each address in hex) and waits on `go`:
 * the test writes the argument and then a command into `go`; APT does it and puts `go` back to 0.
 *
 *   1 info           ap_info into `info` (its len the whole struct's): e
 *   2 open           ap_open(arg): e, and `regs`
 *   3 close          ap_close: e
 *   4 records        the `n` records in `rec` (ooap's test vectors, 96 bytes each) run through the registers as
 *                    ooap's contracts/vectors.md says, each answer 64 bytes in `ans`: the result's 8 bytes, the
 *                    second result's 8, TEXT's 32, ERRCODE ORed as the contract says. A record whose mode isn't the
 *                    one the card was taken in is run after a close and an open in its mode: e the first refusal
 *   5 ftoa           FTOAs for ever, the card held (for Break)
 *   6 time           R1 loaded with `b` (MBF32), then aptreg.s's apt_time(arg): `b` into OPBUF, CMD arg, BUSY waited
 *                    for, between the labels it says (t0, t1); e the ERRCODE
 *   7 exit           ends with exit code arg, whatever it holds
 *   8 child          APT run as a child with "o": e proc_run's
 *   9 peek           the card's R0-R7 read through its registers without taking it (FMT MBF40, FST of each, REGSEL
 *                    put back to 0), into `ans`, 8 bytes each: what a close left
 *  10 load           R0-R7, OPBUF and TEXT given values (a holder's leftovers, for a close to clear): e 0
 *
 * With "o" (a child's): ap_open(APM_ROUND | APM_SINGLE) and ap_close, each said: "apt: o e=E c e=E"; then ends.
 * No printf (the C library kept out): numbers by hand, as memt.c's. */
#include "os.h"

#define RECS 160
#define REC 96
#define ANS 64

/* ooap.inc's (the vendored release's): the scalar registers' offsets in the card's block, and the few commands. */
#define R_STATUS 0x02u
#define R_CONTROL 0x03u
#define R_CMD 0x04u
#define R_REGSEL 0x05u
#define R_FMT 0x06u
#define R_ERRCODE 0x07u
#define R_OPBUF 0x08u
#define R_TEXT 0x40u
#define ST_BUSY 0x80u
#define C_FLD 0x01u
#define C_FST 0x02u
#define C_FCMP 0x0Cu
#define C_FSQRT 0x0Du
#define C_FINT 0x10u
#define C_FTRUNC 0x11u
#define C_FSIN 0x18u
#define C_FATAN2 0x1Cu
#define C_FLN 0x1Eu
#define C_FXMUL 0x20u
#define C_FXRECIP 0x22u
#define C_FTOA 0x30u
#define C_ATOF 0x31u
#define F_MBF40 0u
#define F_MBF32 6u

volatile unsigned char go;
volatile unsigned arg;
volatile unsigned e;
volatile unsigned n;
volatile unsigned long regs;
struct ap_info info;
unsigned char rec[RECS * REC];
unsigned char ans[RECS * ANS];
unsigned char b[4];

volatile unsigned char *apt_regs; /* aptreg.s's: the card's registers */
unsigned char apt_b[4];           /* aptreg.s's: the operand it writes */
unsigned apt_time(unsigned cmd);  /* aptreg.s */
void apt_t0(void);                /* aptreg.s's labels, only their addresses taken */
void apt_t1(void);

static volatile unsigned char *r;
static int held;
static unsigned mode;

static void puthex(unsigned long v)
{
    char t[8];
    int i = 0;

    do {
        t[i++] = "0123456789ABCDEF"[(unsigned)(v & 15u)];
        v >>= 4;
    } while (v);
    while (i)
        con_putc(t[--i]);
}

static void kv(const char *k, unsigned long v)
{
    con_puts(k);
    puthex(v);
}

/* CMD, then BUSY waited for: ERRCODE. */
static unsigned char cmd(unsigned char c)
{
    r[R_CMD] = c;
    while (r[R_STATUS] & ST_BUSY)
        ;
    return r[R_ERRCODE];
}

static void opbuf(const unsigned char *p)
{
    unsigned i;

    for (i = 0; i < 8; i++)
        r[R_OPBUF + i] = p[i];
}

/* The card taken in mode m, if it isn't already in it. */
static unsigned take(unsigned m)
{
    unsigned x;

    if (held && m == mode)
        return 0;
    if (held)
        ap_close();
    held = 0;
    x = ap_open(m, (volatile unsigned char **)&r);
    if (!x) {
        held = 1;
        mode = m;
        regs = (unsigned long)r;
    }
    return x;
}

/* One record (ooap's contracts/vectors.md, "What a build does with a record"; test/oo2's ooap runner's). */
static void record(const unsigned char *p, unsigned char *a)
{
    unsigned char op = p[0], fmt = p[3], out = p[38], err = 0;
    unsigned i;

    r[R_REGSEL] = 0x11;
    r[R_FMT] = fmt;
    opbuf(p + 4);
    if (op >= C_FXMUL && op <= C_FXRECIP)
        err = cmd(op);
    else if (op == C_FTOA) {
        err = cmd(C_FLD);
        err |= cmd(C_FTOA);
    } else {
        if (op == C_ATOF) {
            for (i = 0; i < 32; i++)
                r[R_TEXT + i] = p[48 + i];
            err = cmd(C_ATOF);
        } else if (op == C_FLD)
            err = cmd(C_FLD);
        else {
            if (op != C_FSQRT && op != C_FINT && op != C_FTRUNC && (op < C_FSIN || op > C_FLN || op == C_FATAN2))
                cmd(C_FLD); /* (those read B alone) */
            opbuf(p + 12);
            err = cmd(op);
        }
        if (op != C_FCMP) {
            r[R_FMT] = out;
            if (op == C_FATAN2) {
                r[R_REGSEL] = 0x02;
                err |= cmd(C_FST);
                for (i = 0; i < 8; i++)
                    a[8 + i] = r[R_OPBUF + i];
                r[R_REGSEL] = 0x11;
            }
            err |= cmd(C_FST);
        }
    }
    for (i = 0; i < 8; i++)
        a[i] = r[R_OPBUF + i];
    for (i = 0; i < 32; i++)
        a[16 + i] = r[R_TEXT + i];
    a[48] = err;
}

static void records(void)
{
    unsigned i, j, x;

    e = 0;
    for (i = 0; i < n && i < RECS; i++) {
        for (j = 0; j < ANS; j++)
            ans[i * ANS + j] = 0;
        x = take(rec[i * REC + 2]);
        if (x) {
            if (!e)
                e = x;
            continue;
        }
        record(rec + i * REC, ans + i * ANS);
    }
}

/* The card's registers, from AP_INFO, whether or not anyone holds it. */
static volatile unsigned char *card(void)
{
    info.len = sizeof info;
    ap_info(&info);
    return (volatile unsigned char *)info.regs;
}

static void one(unsigned c)
{
    unsigned i, code, how;
    volatile unsigned char *q;

    switch (c) {
    case 1:
        info.len = sizeof info;
        e = ap_info(&info);
        break;
    case 2:
        held = 0;
        e = ap_open(arg, (volatile unsigned char **)&r);
        regs = e ? 0ul : (unsigned long)r;
        if (!e) {
            held = 1;
            mode = arg;
        }
        break;
    case 3:
        e = ap_close();
        if (!e)
            held = 0;
        break;
    case 4:
        records();
        break;
    case 5:
        con_puts("apt: ftoa\r\n");
        r[R_FMT] = F_MBF32;
        r[R_REGSEL] = 0x11;
        b[0] = 0x01; /* 1.0000001 or so: a long string */
        b[1] = 0x01;
        b[2] = 0x01;
        b[3] = 0x81;
        opbuf(b);
        cmd(C_FLD);
        for (;;)
            cmd(C_FTOA);
    case 6:
        r[R_FMT] = F_MBF32;
        r[R_REGSEL] = 0x11;
        opbuf(b);
        cmd(C_FLD);
        apt_regs = r;
        for (i = 0; i < 4; i++)
            apt_b[i] = b[i];
        e = apt_time(arg);
        break;
    case 7:
        os_exit(arg);
    case 8:
        e = proc_run("SYSTEM:/System/Commands/APT.816", "o", &code, &how);
        break;
    case 9:
        q = card();
        e = q ? 0u : 1u;
        if (q) {
            q[R_FMT] = F_MBF40;
            for (i = 0; i < 8; i++) {
                q[R_REGSEL] = (unsigned char)i;
                q[R_CMD] = C_FST;
                while (q[R_STATUS] & ST_BUSY)
                    ;
                for (code = 0; code < 8; code++)
                    ans[i * 8 + code] = q[R_OPBUF + code];
            }
            q[R_REGSEL] = 0;
        }
        break;
    case 10:
        r[R_FMT] = F_MBF32;
        for (i = 0; i < 8; i++) {
            b[0] = (unsigned char)(i + 1);
            b[1] = 0x22;
            b[2] = 0x33;
            b[3] = (unsigned char)(0x81 + i);
            opbuf(b);
            r[R_REGSEL] = (unsigned char)(i << 4);
            cmd(C_FLD);
        }
        for (i = 0; i < 32; i++)
            r[R_TEXT + i] = (unsigned char)('A' + i % 26u);
        for (i = 0; i < 8; i++)
            r[R_OPBUF + i] = (unsigned char)(0xA5 ^ i);
        e = 0;
        break;
    default:
        e = 0xFFFFu;
    }
}

int main(void)
{
    const char *a = proc_args();
    unsigned c;

    if (a[0] == 'o') {
        c = ap_open(APM_ROUND | APM_SINGLE, (volatile unsigned char **)&r);
        kv("apt: o e=", c);
        kv(" c e=", ap_close());
        con_puts("\r\n");
        return 0;
    }
    kv("apt: at go=", (unsigned long)&go);
    kv(" arg=", (unsigned long)&arg);
    kv(" e=", (unsigned long)&e);
    kv(" n=", (unsigned long)&n);
    kv(" regs=", (unsigned long)&regs);
    kv(" info=", (unsigned long)&info);
    kv(" rec=", (unsigned long)rec);
    kv(" ans=", (unsigned long)ans);
    kv(" b=", (unsigned long)b);
    kv(" t0=", (unsigned long)apt_t0);
    kv(" t1=", (unsigned long)apt_t1);
    con_puts("\r\n");
    for (;;) {
        while (!go)
            ;
        one(go);
        go = 0;
    }
}
