/* host_kio.c: the kernel's side of fs.h on the host (stage S6's tests, hw/future/s6-oofs.md): the block units over
 * image files held in memory, as the card's FAT files are on the OO-2 (unit 0, the whole card, isn't here), and the
 * page allocator over calloc. With host_os.c and fs.c it is the host library the test runs its scripts against. */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "fs.h"
#include "host_kio.h"

#define FILES 16

static struct hk_file {
    char name[64];
    uint8_t *data;
    size_t size;
    int ro;
} files[FILES];
static struct hk_file *units[8];
static uint8_t unit_ro[8];

void hk_reset(void)
{
    unsigned i;

    for (i = 0; i < FILES; i++)
        free(files[i].data);
    memset(files, 0, sizeof files);
    memset(units, 0, sizeof units);
    memset(unit_ro, 0, sizeof unit_ro);
}

void hk_add(const char *name, const uint8_t *data, size_t size, int ro)
{
    unsigned i;

    for (i = 0; i < FILES && files[i].data; i++)
        ;
    if (i == FILES)
        abort();
    strncpy(files[i].name, name, sizeof files[i].name - 1);
    files[i].data = malloc(size ? size : 1);
    memcpy(files[i].data, data, size);
    files[i].size = size;
    files[i].ro = ro;
}

const uint8_t *hk_data(const char *name, size_t *size)
{
    unsigned i;

    for (i = 0; i < FILES; i++)
        if (files[i].data && !strcasecmp(files[i].name, name)) {
            *size = files[i].size;
            return files[i].data;
        }
    return 0;
}

static struct hk_file *unit(unsigned u)
{
    return u < 8 ? units[u] : 0;
}

static uint64_t sectors(const struct hk_file *f)
{
    return (f->size + 511) / 512;        /* as the card's units are: the file's size rounded up (S5) */
}

unsigned kb_info(struct kio_req *r)
{
    struct hk_file *f = unit(r->unit);

    if (!f)
        return r->unit ? K_E_NOTFOUND : K_E_NOMEDIA;
    r->lba = (uint32_t)sectors(f);
    r->flags = (uint8_t)(f->ro || unit_ro[r->unit] ? KIO_RO : 0);
    return 0;
}

static unsigned io(struct kio_req *r, int write)
{
    struct hk_file *f = unit(r->unit);
    uint64_t at, n;
    size_t i;

    if (!f)
        return r->unit ? K_E_NOTFOUND : K_E_NOMEDIA;
    if (r->count < 1 || r->count > KIO_MAX || (uint64_t)r->lba + r->count > sectors(f))
        return K_E_BADARG;
    if (write && (f->ro || unit_ro[r->unit]))
        return K_E_WPROT;
    at = (uint64_t)r->lba * 512;
    n = (uint64_t)r->count * 512;
    for (i = 0; i < n; i++) {           /* (the last sector's bytes past the file's end are 0, and not kept) */
        if (write) {
            if (at + i < f->size)
                f->data[at + i] = ((uint8_t *)r->buf)[i];
        } else
            ((uint8_t *)r->buf)[i] = at + i < f->size ? f->data[at + i] : 0;
    }
    return 0;
}

unsigned kb_read(struct kio_req *r)
{
    return io(r, 0);
}

unsigned kb_write(struct kio_req *r)
{
    return io(r, 1);
}

unsigned kb_barrier(struct kio_req *r)
{
    return unit(r->unit) ? 0 : K_E_NOTFOUND;
}

unsigned kb_mount(struct kio_req *r)
{
    unsigned i;

    if (r->unit < 1 || r->unit > 7)
        return K_E_BADARG;
    if (units[r->unit])
        return K_E_BUSY;
    for (i = 0; i < FILES; i++)
        if (files[i].data && !strcasecmp(files[i].name, (const char *)r->buf)) {
            units[r->unit] = &files[i];
            unit_ro[r->unit] = (uint8_t)((r->flags & KIO_RO) != 0);
            return 0;
        }
    return K_E_NOTFOUND;
}

unsigned kb_unmount(struct kio_req *r)
{
    if (r->unit < 1 || r->unit > 7 || !units[r->unit])
        return K_E_NOTFOUND;
    units[r->unit] = 0;
    return 0;
}

void *kp_alloc(unsigned pages)
{
    return calloc(pages, 256);
}

void kp_free(void *p)
{
    free(p);
}

/* The host has no clock (S6's tests compare its volumes with the OO-2's, run with the clock LOST): no time, so
 * liboofs dates everything 0 here as there. */
unsigned kt_time(struct os_time *t)
{
    (void)t;
    return K_E_NOTIME;
}
