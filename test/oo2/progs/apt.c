/* apt.c: (OODOS 2.14, oodos issue 13) group $15's test program: a .816 the shell runs as APT, which takes the OO-AP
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
 * (OODOS 2.18, oodos issue 272: the jobs and the direct mode)
 *  11 call           os_call(fnum, &blk): e, and ra and rx its A and X (the test lays out the block)
 *  12 calla          os_call(fnum, arg, ay): e, ra, rx; ay back to 0 (2.18, oodos issue 303: a bank for MEM_FREE)
 *  13 jobs           the `n` job records packed in `rec` (ooap's job vectors, each its own length) run through
 *                    ap_alloc, ap_write, ap_job and ap_read, the card taken in each one's mode, the JOB's handle
 *                    names mapped to OODOS's (a name the record doesn't list to one no handle has); each one's
 *                    answer packed in `ans`: its status, done, first and the first call's error (2 bytes each), R0-R7
 *                    after it (MBF40, 5 bytes each), then each handle's bytes after it; e the first error
 *  14 threads        a second thread and the main one each `arg` rounds of ap_write, an IADD job and ap_read on a
 *                    handle of its own, each round's bytes checked: e the first error, ra the rounds whose bytes
 *                    came back wrong
 *  15 direct         ap_direct, then the script in `rec` run on the registers it gives (each step 4 bytes: 'w' a
 *                    byte written at an offset, 'r' a byte read into `ans`, 'p' DSTAT polled until BUSY clears,
 *                    0 the end): e ap_direct's error, ra the bytes read
 *  16 ring time      aptreg.s's apt_jt: AP_JOB of the block in `blk`, between the labels t2 and t3: e its error
 *  17 direct time    aptreg.s's apt_dt: the DOP in `b` issued and DSTAT polled, between t4 and t5
 *  18 child n        APT run as a child with "n": e proc_run's
 * (OODOS 2.18, oodos issue 303)
 *  19 background     a second thread calls os_call(fnum, &bblk), its error into be and then bd 1 (bd 0 until it has),
 *                    while this one goes on taking commands: e th_start's
 *  20 join           the second thread joined: e th_join's
 * (OODOS 2.18, oodos issue 307)
 *  21 idle thread    a detached thread, `arg` 0 or 1 its slot: its local's address into ts[arg] (0 until it has),
 *                    then it waits (TH_WAIT) until tq[arg] is not 0 and ends: e th_startb's
 *  22 wake           tq[arg] set and its thread woken (TH_WAKE), which then ends: e th_wake's
 *
 * With "o" (a child's): ap_open(APM_ROUND | APM_SINGLE) and ap_close, each said: "apt: o e=E c e=E"; then ends.
 * With "n" (2.18): each of AP_ALLOC to AP_DIRECT called once, a block of 64 zeros its len 64 (A 0 for AP_FREE and
 * AP_DIRECT), and each error said in turn: "apt: n E E ..."; then ends.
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
volatile unsigned fnum;
volatile unsigned ra, rx;
unsigned char blk[64];
volatile unsigned ay;                   /* (2.18) calla's Y */
unsigned char bblk[64];                 /* (2.18) the second thread's block, */
volatile unsigned be, bd;               /*   its error, and 1 once it has it */
static unsigned bfn, bid;
volatile unsigned long ts[2];           /* (2.18, oodos issue 307) each idle thread's local's address, */
volatile unsigned tq[2];                /*   and not 0: it ends */

volatile unsigned char *apt_regs; /* aptreg.s's: the card's registers */
unsigned char apt_b[4];           /* aptreg.s's: the operand it writes */
unsigned apt_time(unsigned cmd);  /* aptreg.s */
void apt_t0(void);                /* aptreg.s's labels, only their addresses taken */
void apt_t1(void);
unsigned apt_jt(void);            /* aptreg.s: AP_JOB of apt_jb's block, timed (t2, t3) */
void apt_dt(void);                /* aptreg.s: the DOP in apt_b issued at apt_regs, BUSY waited for (t4, t5) */
void apt_t2(void);
void apt_t3(void);
void apt_t4(void);
void apt_t5(void);
unsigned char *apt_jb;            /* aptreg.s's: the block apt_jt calls with */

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

/* ---- (2.18) the jobs and the direct mode ---- */

#define R_DSTAT 0x6Du
#define DS_BUSY 0x80u
#define J_A 12u
#define J_B 22u
#define J_D 32u

static struct ap_alloc al;
static struct ap_xfer xf;
static struct ap_job jbk;

static unsigned w16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static void put16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static unsigned xfer(unsigned rd, unsigned h, void *buf, unsigned long len)
{
    xf.len = sizeof xf;
    xf.handle = h;
    xf.buf = buf;
    xf.offset = 0;
    xf.length = len;
    return rd ? ap_read(&xf) : ap_write(&xf);
}

/* One job record (ooap's contracts/vectors.md, "What a build does with a record"), its answer at a; the answer's
 * length back. */
static unsigned jobrec(const unsigned char *p, unsigned char *a)
{
    unsigned names[4], mine[4], slots[4], k, nh, x, err = 0, run, at, j, nm;
    const unsigned char *q;

    x = take(p[2]);
    if (x)
        err = x;
    r[R_FMT] = F_MBF40;
    for (k = 0; k < 8; k++) {
        for (j = 0; j < 8; j++)
            r[R_OPBUF + j] = j < 5 ? p[56 + 5 * k + j] : 0;
        r[R_REGSEL] = (unsigned char)(k << 4);
        cmd(C_FLD);
    }
    r[R_REGSEL] = 0;
    nh = p[137];
    q = p + 152;
    for (k = 0; k < nh && k < 4; k++) {
        names[k] = w16(q);
        slots[k] = w16(q + 2);
        al.len = sizeof al;
        al.bytes = (unsigned long)slots[k] * 8u;
        al.flags = 0;
        mine[k] = 0;
        x = ap_alloc(&al, &mine[k]);
        if (x && !err)
            err = x;
        x = xfer(0, mine[k], (void *)(q + 8), (unsigned long)slots[k] * 8u);
        if (x && !err)
            err = x;
        q += 8 + 16u * slots[k];
    }
    jbk.len = sizeof jbk;
    jbk.flags = 0;
    for (j = 0; j < AP_JOBLEN; j++)
        jbk.rec[j] = p[8 + j];
    for (j = J_A; j <= J_D; j += 10) {
        nm = w16(jbk.rec + j);
        if (!nm)
            continue;
        x = 0xFF00u | nm;               /* a name no handle has */
        for (k = 0; k < nh && k < 4; k++)
            if (names[k] == nm)
                x = mine[k];
        put16(jbk.rec + j, x);
    }
    x = ap_job(&jbk, &run);
    if (x && !err)
        err = x;
    put16(a, jbk.status);
    put16(a + 2, jbk.done);
    put16(a + 4, jbk.first);
    put16(a + 6, err);
    r[R_FMT] = F_MBF40;
    for (k = 0; k < 8; k++) {
        r[R_REGSEL] = (unsigned char)k;
        cmd(C_FST);
        for (j = 0; j < 5; j++)
            a[8 + 5 * k + j] = r[R_OPBUF + j];
    }
    r[R_REGSEL] = 0;
    at = 48;
    for (k = 0; k < nh && k < 4; k++) {
        x = xfer(1, mine[k], a + at, (unsigned long)slots[k] * 8u);
        if (x && !err)
            put16(a + 6, err = x);
        at += 8u * slots[k];
        ap_free(mine[k]);
    }
    return at;
}

static void jobs(void)
{
    unsigned i;
    unsigned char *p = rec, *a = ans;

    e = 0;
    for (i = 0; i < n; i++) {
        unsigned char *a0 = a;

        a += jobrec(p, a);
        if (!e)
            e = w16(a0 + 6);
        p += w16(p + 4);
    }
}

/* One thread's rounds (command 14, the example overlay loaded): its own handle of 16384 slots, each round's first 32
 * written (a word in each), doubled by the overlay's IADD over 8192 (A + A into D, D from slot 8192: long enough that
 * the call waits, and the other thread runs), D's first 32 read back and checked. Back: the rounds that came back
 * wrong; thr_e its first error. */
static unsigned thr_e[2];
static unsigned thr_bad[2];
static unsigned char thr_buf[2][256];
static unsigned thr_rounds;

static unsigned rounds(void *who)
{
    unsigned t = (unsigned)(unsigned long)who, h = 0, i, k, x, run, bad = 0;
    unsigned char *buf = thr_buf[t];
    struct ap_alloc a;
    struct ap_xfer w;
    struct ap_job j;

    a.len = sizeof a;
    a.bytes = 16384ul * 8;
    a.flags = 0;
    x = ap_alloc(&a, &h);
    if (x) {
        thr_e[t] = x;
        return 0;
    }
    for (i = 0; i < thr_rounds; i++) {
        for (k = 0; k < 256; k++)
            buf[k] = 0;
        for (k = 0; k < 32; k++)
            put16(buf + 8 * k, (t << 12) + (i << 5) + k);
        w.len = sizeof w;
        w.handle = h;
        w.buf = buf;
        w.offset = 0;
        w.length = 256;
        x = ap_write(&w);
        for (k = 0; k < sizeof j; k++)
            ((unsigned char *)&j)[k] = 0;
        j.len = sizeof j;
        j.rec[0] = 0x81;                /* the overlay's IADD, INT32, 8192 elements: D (from slot 8192) = A + A */
        j.rec[2] = 0;                   /* the widths: slots */
        j.rec[3] = 4;
        put16(j.rec + 4, 8192);
        put16(j.rec + J_A, h);
        put16(j.rec + J_B, h);
        put16(j.rec + J_D, h);
        put16(j.rec + J_D + 2, 8192);
        j.rec[J_A + 5] = j.rec[J_B + 5] = j.rec[J_D + 5] = 1;
        if (!x)
            x = ap_job(&j, &run);
        if (!x && j.status)
            x = 0x100u | j.status;
        for (k = 0; k < 256; k++)
            buf[k] = 0;
        w.offset = 8192ul * 8;
        if (!x)
            x = ap_read(&w);
        if (x && !thr_e[t])
            thr_e[t] = x;
        for (k = 0; k < 32; k++)
            if (w16(buf + 8 * k) != 2u * ((t << 12) + (i << 5) + k)) {
                bad++;
                break;
            }
    }
    ap_free(h);
    thr_bad[t] = bad;
    return 0;
}

static void threads(void)
{
    unsigned id = 0, code;

    thr_rounds = arg;
    thr_e[0] = thr_e[1] = thr_bad[0] = thr_bad[1] = 0;
    e = th_start(rounds, (void *)1ul, 0, &id);
    if (e)
        return;
    rounds((void *)0ul);
    th_join(id, 0, &code);
    e = thr_e[0] ? thr_e[0] : thr_e[1];
    ra = thr_bad[0] + thr_bad[1];
}

/* Command 15: the script in rec, on the registers ap_direct gives. */
static void direct(void)
{
    volatile unsigned char *d;
    const unsigned char *p = rec;
    unsigned k = 0;

    e = ap_direct(&d);
    ra = 0;
    if (e)
        return;
    for (; p[0]; p += 4) {
        if (p[0] == 'w')
            d[p[1]] = p[2];
        else if (p[0] == 'r')
            ans[k++] = d[p[1]];
        else if (p[0] == 'p')
            while (d[R_DSTAT] & DS_BUSY)
                ;
    }
    ra = k;
}

/* Command 19's thread: os_call(bfn, &bblk). */
static unsigned bcall(void *a)
{
    unsigned long p = (unsigned long)bblk;

    (void)a;
    be = os_call(bfn, (unsigned)p, (unsigned)(p >> 16), 0);
    bd = 1;
    return 0;
}

/* Command 21's thread: its local's address said, then asleep until its tq is set. */
static unsigned idle(void *a)
{
    unsigned i = (unsigned)(unsigned long)a;
    volatile unsigned char here = 0;

    ts[i] = (unsigned long)&here;
    while (!tq[i])
        th_wait(&tq[i], 0, 0, 0, 0);
    return here;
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
    case 11: {
        struct os_regs q;
        unsigned long p = (unsigned long)blk;

        e = os_call(fnum, (unsigned)p, (unsigned)(p >> 16), &q);
        ra = e ? 0 : q.a;
        rx = e ? 0 : q.x;
        break;
    }
    case 12: {
        struct os_regs q;

        e = os_call(fnum, arg, ay, &q);
        ay = 0;
        ra = e ? 0 : q.a;
        rx = e ? 0 : q.x;
        break;
    }
    case 13:
        jobs();
        break;
    case 14:
        threads();
        break;
    case 15:
        direct();
        break;
    case 16:
        apt_jb = blk;
        e = apt_jt();
        break;
    case 17:
        apt_regs = r;
        apt_dt();
        e = 0;
        break;
    case 18:
        e = proc_run("SYSTEM:/System/Commands/APT.816", "n", &code, &how);
        break;
    case 19:
        bfn = fnum;
        be = 0;
        bd = 0;
        e = th_start(bcall, 0, 0, &bid);
        break;
    case 20:
        e = th_join(bid, 0, &code);
        break;
    case 21: {
        struct th_start t;
        unsigned id;

        ts[arg & 1] = 0;
        tq[arg & 1] = 0;
        t.len = sizeof t;
        t.flags = THF_DETACH;
        t.entry = (unsigned long)idle;
        t.arg = arg & 1;
        t.stack = 0;
        t.dp = 0;
        e = th_startb(&t, &id);
        break;
    }
    case 22:
        tq[arg & 1] = 1;
        e = th_wake(&tq[arg & 1], 0, 0);
        break;
    default:
        e = 0xFFFFu;
    }
}

int main(void)
{
    const char *a = proc_args();
    unsigned c;

    if (a[0] == 'n') {
        con_puts("apt: n");
        for (c = AP_ALLOC; c <= AP_DIRECT; c++) {
            unsigned long p = (unsigned long)blk;
            unsigned k;

            for (k = 0; k < sizeof blk; k++)
                blk[k] = 0;
            blk[0] = sizeof blk;
            kv(" ", c == AP_FREE || c == AP_DIRECT ? os_call(c, 0, 0, 0)
                                                   : os_call(c, (unsigned)p, (unsigned)(p >> 16), 0));
        }
        con_puts("\r\n");
        return 0;
    }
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
    kv(" fnum=", (unsigned long)&fnum);
    kv(" ra=", (unsigned long)&ra);
    kv(" rx=", (unsigned long)&rx);
    kv(" blk=", (unsigned long)blk);
    kv(" t2=", (unsigned long)apt_t2);
    kv(" t3=", (unsigned long)apt_t3);
    kv(" t4=", (unsigned long)apt_t4);
    kv(" t5=", (unsigned long)apt_t5);
    kv(" ay=", (unsigned long)&ay);
    kv(" bblk=", (unsigned long)bblk);
    kv(" be=", (unsigned long)&be);
    kv(" bd=", (unsigned long)&bd);
    kv(" ts=", (unsigned long)ts);
    kv(" tq=", (unsigned long)tq);
    con_puts("\r\n");
    for (;;) {
        while (!go)
            ;
        one(go);
        go = 0;
    }
}
