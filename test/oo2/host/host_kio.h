/* host_kio.h: the host's block units and the script runner, for test_oo2_fs.cpp (C linkage). */
#ifndef HOST_KIO_H
#define HOST_KIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void hk_reset(void);                                            /* every file and unit forgotten */
void hk_add(const char *name, const uint8_t *data, size_t size, int ro);   /* a file, as on the card */
const uint8_t *hk_data(const char *name, size_t *size);         /* its bytes now */
void hk_begin(void);                                            /* fs_init, a program's record */
void hk_end(void);                                              /* the program's end: fs_end */
unsigned long fst_run(char *script, char *log, unsigned long cap);  /* fstest.c's script, run */

#ifdef __cplusplus
}
#endif

#endif
