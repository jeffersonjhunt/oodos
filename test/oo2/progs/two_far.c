/* two_far.c: two.c's far half (hw/future/s7-loader.md, "The tests"): built into TWO.816's second code segment, a bank
 * of its own; its data (and two.c's) in a third. */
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

/* (Through a local: vbcc's 65816 code at -O0 for "return far_words[i];" loads the pointer's high word into A,
 * moves it nowhere, and loads the low word over it with X reloaded as the index, so the bank is lost. Seen at S7.) */
const char *far_word(unsigned i)
{
    const char *p = far_words[i];

    return p;
}
