/* SPDX-License-Identifier: GPL-3.0-only */

/* Speed Boost's instruction patches: which ARM word goes where for each
 * level, kept apart from main.c so the host tests can check every word. All
 * sites are raw word sites declared in manifest.toml, in this order. */

#ifndef SPEED_TWEAKS_H
#define SPEED_TWEAKS_H

#include <stdint.h>

enum raw_site {
    SITE_WHEEL_DEADZONE, /* 0x0805f6c4 Wheel_HandleInterrupt: moveq r0, #6 */
    SITE_ANIM_DURATION,  /* 0x081560c0 animation object init: mov r7, r2 */
    SITE_ACCEL_NEXT,     /* 0x081b0d88 WheelAccumulator: ldr r1, [r4, #48] */
    SITE_ACCEL_RESET,    /* 0x081b0dd0 the same */
    SITE_COUNT
};

struct site_info {
    uint32_t address, stock;
};

extern const struct site_info site_info[SITE_COUNT];

/* One level of a tweak: up to two words to patch, site and word each. */
struct patch {
    int8_t site;  /* enum raw_site, -1 for none */
    uint32_t word;
};

#define MAX_PATCHES 2

struct level {
    const char *label;
    struct patch patches[MAX_PATCHES];
};

enum tweak { TWEAK_WHEEL, TWEAK_ACCEL, TWEAK_ANIM, TWEAK_COUNT };

#define MAX_LEVELS 4

struct tweak_info {
    const char *name;
    int level_count;
    struct level levels[MAX_LEVELS]; /* level 0 is stock: no patches */
};

extern const struct tweak_info tweak_info[TWEAK_COUNT];

#endif
