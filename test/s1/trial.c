/* trial.c: stage S1's OOFS trial, the same on the 65C816 and the host. On a block device of RAM it makes a volume
 * with OOFS's own mkfs (1 MiB, 512-byte blocks, 4 KiB nodes, the default intent log, no clock so every date is 0),
 * creates a folder and TRIAL_FILES files in the root (enough to split the catalog's 4 KiB leaves), looks each up,
 * unmounts, mounts again read-only and looks one up. Every result is printed, and the harness holds the 65C816's
 * lines and the device's bytes to the host's (host_ref.c). s1_mark brackets each create and lookup, for the cycles
 * of an insert into a tree of 4 KiB nodes. */
#include <string.h>
#include "oofs.h"
#include "s1.h"

#define TRIAL_FILES     120u
#define TRIAL_NODE      4096u

static struct oofs vol;
static uint8_t nodes[OOFS_NODE_BUFS * TRIAL_NODE];
static struct oofs_entry ent;

static uint16_t name_of(uint8_t *name, uint16_t i)
{
    memcpy(name, "File", 4);
    name[4] = (uint8_t)('0' + i / 100u);
    name[5] = (uint8_t)('0' + i / 10u % 10u);
    name[6] = (uint8_t)('0' + i % 10u);
    return 7;
}

int trial(const struct oofs_dev *dev)
{
    struct oofs_mkfs_opts o;
    uint8_t name[8];
    uint32_t idsum = 0, folder = 0;
    uint16_t i, len, ok;
    int r, bad = 0;

    oofs_init(&vol, dev, 0, 0, nodes, TRIAL_NODE);
    memcpy(vol.writer, "OOS1", 4);
    o.total_blocks = dev->sectors;
    o.block_shift = 9;
    o.node_shift = 12;
    o.log_nodes = oofs_mkfs_default_log(o.total_blocks, o.block_shift, o.node_shift);
    o.name_length = 2;
    o.name = (const uint8_t *)"S1";
    s1_say("trial log nodes", (long)o.log_nodes);

    s1_mark(S1_MARK_MKFS_IN);
    r = oofs_mkfs(&vol, &o);
    s1_mark(S1_MARK_MKFS_OUT);
    s1_say("trial mkfs", r);
    bad |= r;

    r = oofs_mount(&vol, 0);
    s1_say("trial mount", r);
    bad |= r;

    r = oofs_create(&vol, OOFS_ID_ROOT, (const uint8_t *)"Folder", 6, OOFS_KIND_FOLDER, &ent);
    folder = ent.id;
    s1_say("trial folder", r);
    s1_say("trial folder id", (long)folder);
    bad |= r;

    ok = 0;
    for (i = 0; i < TRIAL_FILES; i++) {
        len = name_of(name, i);
        s1_mark(S1_MARK_INS_IN);
        r = oofs_create(&vol, OOFS_ID_ROOT, name, len, OOFS_KIND_FILE, &ent);
        s1_mark(S1_MARK_INS_OUT);
        if (r == OOFS_OK) {
            ok++;
            idsum = idsum * 33u + ent.id;
        } else if (!bad) {
            s1_say("trial create failed at", (long)i);
            s1_say("trial create error", r);
            bad = r;
        }
    }
    s1_say("trial creates", (long)ok);
    s1_say("trial create ids", (long)(idsum & 0x7FFFFFFFUL));
    s1_say("trial catalog records", (long)vol.cat.records);
    s1_say("trial catalog nodes", (long)vol.cat.nodes);
    s1_say("trial catalog depth", (long)vol.cat.depth);

    ok = 0;
    idsum = 0;
    for (i = 0; i < TRIAL_FILES; i++) {
        len = name_of(name, i);
        s1_mark(S1_MARK_LK_IN);
        r = oofs_lookup(&vol, OOFS_ID_ROOT, name, len, &ent);
        s1_mark(S1_MARK_LK_OUT);
        if (r == OOFS_OK && ent.kind == OOFS_KIND_FILE && ent.parent == OOFS_ID_ROOT) {
            ok++;
            idsum = idsum * 33u + ent.id;
        }
    }
    s1_say("trial lookups", (long)ok);
    s1_say("trial lookup ids", (long)(idsum & 0x7FFFFFFFUL));
    s1_say("trial lookup missing", oofs_lookup(&vol, OOFS_ID_ROOT, (const uint8_t *)"Nope", 4, &ent));
    s1_say("trial lookup folder", oofs_lookup(&vol, OOFS_ID_ROOT, (const uint8_t *)"FOLDER", 6, &ent));
    s1_say("trial lookup folder id", (long)ent.id);

    r = oofs_unmount(&vol);
    s1_say("trial unmount", r);
    bad |= r;

    r = oofs_mount(&vol, OOFS_MOUNT_RDONLY);
    s1_say("trial mount ro", r);
    r = oofs_lookup(&vol, OOFS_ID_ROOT, (const uint8_t *)"file077", 7, &ent);
    s1_say("trial lookup ro", r);
    s1_say("trial lookup ro id", (long)ent.id);
    r = oofs_unmount(&vol);
    s1_say("trial unmount ro", r);
    return bad;
}
