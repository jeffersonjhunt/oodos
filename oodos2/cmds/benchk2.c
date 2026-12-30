/* benchk2.c: BENCH's kernels a second time, for its second thread (OODOS 2.18, oodos issue 264, step B1 of the oocs
 * wiki's "OODOS threads and OOGS jobs"). The kernels keep their state in benchk.c's own statics (the int kernel's
 * program's variables, the random numbers, frame's tables), so two threads may not run the same kernel's code at once.
 * This file is benchk.c compiled again with its public names renamed, each bk_ as bk2_ (benchk.h declares them), so
 * the second thread has statics of its own and runs exactly the same code: its work and its time are the first's. */
#define bk_soft     bk2_soft
#define bk_untimed  bk2_untimed
#define bk_int      bk2_int
#define bk_mem      bk2_mem
#define bk_sort     bk2_sort
#define bk_str      bk2_str
#define bk_fix      bk2_fix
#define bk_float    bk2_float
#define bk_frame    bk2_frame
#define BK_INT_COPY '2'                 /* its int program's marker: BK_INT_MARK2 */
#include "benchk.c"
