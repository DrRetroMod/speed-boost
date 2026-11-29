/* SPDX-License-Identifier: GPL-3.0-only */

#include "mode.h"

uint32_t mode_cap(int mode)
{
    switch (mode) {
    case MODE_12:
        return 12u * MIB;
    case MODE_8:
        return 8u * MIB;
    case MODE_6:
        return 6u * MIB; /* the firmware's own minimum */
    default:
        return 0;
    }
}

uint32_t readahead_apply(uint32_t computed, uint32_t cap)
{
    /* Stock: movlt after a signed cmp. */
    uint32_t bytes = (int32_t)computed < (int32_t)STOCK_MINIMUM ? STOCK_MINIMUM : computed;
    if (cap && cap >= STOCK_MINIMUM && bytes > cap)
        bytes = cap;
    return bytes;
}
