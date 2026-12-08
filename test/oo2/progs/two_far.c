/* two_far.c: two.c's far half (hw/future/s7-loader.md, "The tests"): built into TWO.816's second code segment; its
 * data (and two.c's) in a third. */
#include "os.h"

static const char *const far_words[] = { "one", "two", "three" };
extern unsigned counter;                        /* two.c's, in the data segment */

unsigned far_add(unsigned a, unsigned b)
{
    return a + b;
}

unsigned far_count(void)
{
    return ++counter;
}

const char *far_word(unsigned i)
{
    const char *p = far_words[i];

    return p;
}
