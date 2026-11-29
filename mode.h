/* SPDX-License-Identifier: GPL-3.0-only */

/* Speed Boost's Music Buffer logic, built as is by the host tests. */

#ifndef MUSIC_BUFFER_H
#define MUSIC_BUFFER_H

#include <stdint.h>

#define MIB (1u << 20)

/* The firmware's minimum read-ahead, from MediaPlayer_GetReadAheadBytes
 * (0x0822c944: cmp r0, #0x600000; movlt r0, #0x600000). */
#define STOCK_MINIMUM (6u * MIB)

/* Stored by value: append new modes at the end. */
enum mode { MODE_OFF, MODE_12, MODE_8, MODE_6, MODE_COUNT };

/* The cap a mode sets, 0 for none. */
uint32_t mode_cap(int mode);

/* The read-ahead the firmware computed (the whole block cache - 10 MiB, as
 * a signed number that is negative when the cache is smaller), with the
 * stock minimum applied exactly as the replaced instructions did (a signed
 * compare), then capped. Never below the stock minimum. */
uint32_t readahead_apply(uint32_t computed, uint32_t cap);

#endif
