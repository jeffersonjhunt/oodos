/* zipfmt.h: what ZIP (zip.c) and UNZIP (unzip.c) know of a ZIP archive (OODOS 2.8: hw/future/shell-programs.md,
 * section 5), from what PKWARE's format note says the format is, in our own words: each entry a local header, its
 * name and extra fields, then its data; after the entries the central directory, a record an entry, then its end
 * record. Numbers little-endian. No ZIP64, no encryption, one disk.
 *
 * The extra field of ours: ID 0x4F4F ("OO"), checked against the IDs the format note's registry lists (none is
 * 0x4F4F; hw/future/shell-programs.md, "Milestone 4, as built"). Its bytes: a version (1), OOFS's type (4 bytes)
 * and creator (4), and its flags (2, FSF_). A later version adds at the end; a reader takes what it knows and
 * skips the rest by the field's length. */
#ifndef OODOS2_ZIPFMT_H
#define OODOS2_ZIPFMT_H

#define ZS_LOCAL        0x04034B50UL    /* a local header's signature */
#define ZS_CENTRAL      0x02014B50UL    /* a central directory record's */
#define ZS_END          0x06054B50UL    /* the central directory's end record's */
#define ZL_SIZE         30u             /* a local header, before its name */
#define ZC_SIZE         46u             /* a central record, before its name */
#define ZE_SIZE         22u             /* the end record, before its comment */

/* a local header's fields, by offset */
#define ZL_NEED         4u              /* the version needed to extract */
#define ZL_FLAGS        6u
#define ZL_METHOD       8u
#define ZL_TIME         10u             /* FAT's time, then its date: OOFS's packed date as it is */
#define ZL_CRC          14u
#define ZL_CSIZE        18u
#define ZL_USIZE        22u
#define ZL_NAMELEN      26u
#define ZL_XLEN         28u
/* a central record's */
#define ZC_MADEBY       4u              /* the version, and the system in its high byte (0 MS-DOS) */
#define ZC_NEED         6u
#define ZC_FLAGS        8u
#define ZC_METHOD       10u
#define ZC_TIME         12u
#define ZC_CRC          16u
#define ZC_CSIZE        20u
#define ZC_USIZE        24u
#define ZC_NAMELEN      28u
#define ZC_XLEN         30u
#define ZC_COMLEN       32u
#define ZC_DISK         34u
#define ZC_INTERNAL     36u
#define ZC_EXTERNAL     38u             /* MS-DOS's attributes in its low byte */
#define ZC_OFFSET       42u             /* the local header's place */
/* the end record's */
#define ZE_DISK         4u
#define ZE_CDDISK       6u
#define ZE_ENTRIES      8u              /* on this disk */
#define ZE_TOTAL        10u
#define ZE_CDSIZE       12u
#define ZE_CDOFFSET     16u
#define ZE_COMLEN       20u

#define ZF_ENCRYPTED    0x0001u         /* general purpose flags */
#define ZF_DESCRIPTOR   0x0008u         /* the CRC and sizes after the data (and in the central record) */
#define ZF_UTF8         0x0800u         /* the name is UTF-8 */

#define ZM_STORED       0u
#define ZM_DEFLATED     8u

#define ZA_RDONLY       0x01u           /* MS-DOS's attributes */
#define ZA_HIDDEN       0x02u
#define ZA_SYSTEM       0x04u
#define ZA_DIR          0x10u
#define ZA_ARCHIVE      0x20u

#define ZX_OO           0x4F4Fu         /* our extra field's ID */
#define ZX_OO_LEN       11u             /*   its length, version 1 */
#define ZX_UPATH        0x7075u         /* the Unicode path field (version, the header name's CRC, the name in UTF-8) */

#endif
