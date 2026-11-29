/* SPDX-License-Identifier: GPL-3.0-only */

/* Host tests of the read-ahead rule:
 *   cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      test.c mode.c -o build/test-speed-boost && build/test-speed-boost */

#include "mode.h"
#include <stdio.h>

static int failures;

#define CHECK(cond, ...)                                                               \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            failures++;                                                                \
            fprintf(stderr, "%s:%d: ", __FILE__, __LINE__);                            \
            fprintf(stderr, __VA_ARGS__);                                              \
            fputc('\n', stderr);                                                       \
        }                                                                              \
    } while (0)

/* The stock function: total - 10 MiB, then cmp/movlt against 6 MiB. */
static uint32_t stock(uint32_t cache)
{
    int32_t r = (int32_t)(cache - 10u * MIB);
    return r < (int32_t)STOCK_MINIMUM ? STOCK_MINIMUM : (uint32_t)r;
}

int main(void)
{
    /* Off reproduces stock for every cache size, including ones smaller
     * than 10 MiB, where the subtraction goes negative. */
    for (uint32_t cache = 0; cache <= 64u * MIB; cache += 256u * 1024u)
        CHECK(readahead_apply(cache - 10u * MIB, 0) == stock(cache), "off at %u", cache);

    /* The user's iPod: a 32 MiB cache, 22 MiB stock. */
    uint32_t computed = 32u * MIB - 10u * MIB;
    CHECK(readahead_apply(computed, 0) == 22u * MIB, "stock 22");
    CHECK(readahead_apply(computed, mode_cap(MODE_12)) == 12u * MIB, "cap 12");
    CHECK(readahead_apply(computed, mode_cap(MODE_8)) == 8u * MIB, "cap 8");
    CHECK(readahead_apply(computed, mode_cap(MODE_6)) == 6u * MIB, "cap 6");
    CHECK(readahead_apply(1u * MIB, mode_cap(MODE_6)) == 6u * MIB, "6 floor");

    /* A cap never lifts a smaller value, and nothing goes below 6 MiB. */
    CHECK(readahead_apply(7u * MIB, mode_cap(MODE_8)) == 7u * MIB, "below cap");
    CHECK(readahead_apply(1u * MIB, mode_cap(MODE_8)) == STOCK_MINIMUM, "min");
    CHECK(readahead_apply((uint32_t)-5, mode_cap(MODE_12)) == STOCK_MINIMUM, "negative");
    CHECK(readahead_apply(computed, 4u * MIB) == 22u * MIB, "cap under minimum ignored");

    CHECK(mode_cap(MODE_OFF) == 0 && mode_cap(99) == 0, "caps");

    if (failures)
        fprintf(stderr, "%d failure(s)\n", failures);
    else
        puts("speed-boost: all tests passed");
    return failures != 0;
}
