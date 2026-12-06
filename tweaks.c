/* SPDX-License-Identifier: GPL-3.0-only */

#include "tweaks.h"

const struct site_info site_info[SITE_COUNT] = {
    [SITE_WHEEL_DEADZONE] = {0x0805f6c4, 0x03a00006}, /* moveq r0, #6 */
    [SITE_ANIM_DURATION] = {0x081560c0, 0xe1a07002},  /* mov r7, r2 */
    [SITE_ACCEL_NEXT] = {0x081b0d88, 0xe5941030},     /* ldr r1, [r4, #48] */
    [SITE_ACCEL_RESET] = {0x081b0dd0, 0xe5941030},    /* ldr r1, [r4, #48] */
};

#define NONE {-1, 0}

const struct tweak_info tweak_info[TWEAK_COUNT] = {
    /* The dead zone Wheel_HandleInterrupt arms on finger lift: per-packet
     * moves below it are collected and, once past 3 positions, discarded. */
    [TWEAK_WHEEL] = {"Wheel Response", 4, {
        {"Stock", {NONE, NONE}},
        {"Fast", {{SITE_WHEEL_DEADZONE, 0x03a00004}, NONE}},   /* moveq r0, #4 */
        {"Faster", {{SITE_WHEEL_DEADZONE, 0x03a00002}, NONE}},   /* moveq r0, #2 */
        {"Fastest", {{SITE_WHEEL_DEADZONE, 0x03a00000}, NONE}}, /* moveq r0, #0 */
    }},
    /* How often the scroll multiplier doubles while turning: stock reads the
     * accumulator's interval, 350 ms in every accelerating list. */
    [TWEAK_ACCEL] = {"Scroll Speed-up", 4, {
        {"Stock", {NONE, NONE}},
        {"Fast", {{SITE_ACCEL_NEXT, 0xe3a010fa},   /* mov r1, #250 */
                    {SITE_ACCEL_RESET, 0xe3a010fa}}},
        {"Faster", {{SITE_ACCEL_NEXT, 0xe3a01096},  /* mov r1, #150 */
                     {SITE_ACCEL_RESET, 0xe3a01096}}},
        {"Fastest", {{SITE_ACCEL_NEXT, 0xe3a01064}, /* mov r1, #100 */
                     {SITE_ACCEL_RESET, 0xe3a01064}}},
    }},
    /* The duration every timed animation object takes (0x0815609c, from the
     * UI_* slides and transitions, the views they hold in the background,
     * Cover Flow and more): r7 holds only it. Scaling them all alike keeps
     * paired animations in step; 0.4-0.5.1 scaled only the UI builder's,
     * so a held old screen outlasted the new one's slide and flashed back.
     * The duration is a divisor (0x0802c90c divides by 65 x duration, and
     * jumps wild on 0), so no level may turn a duration into 0: Apple passes
     * 1 from two callers, which rules out a plain quarter (lsr #2). Fastest
     * is 1 ms for every animation instead, nonzero always. */
    [TWEAK_ANIM] = {"Menu Animations", 4, {
        {"Stock", {NONE, NONE}},
        {"Fast", {{SITE_ANIM_DURATION, 0xe0427122}, NONE}},   /* r7 = r2 - r2/4 */
        {"Faster", {{SITE_ANIM_DURATION, 0xe04270a2}, NONE}}, /* r7 = r2 - r2/2 */
        {"Fastest", {{SITE_ANIM_DURATION, 0xe3a07001}, NONE}}, /* mov r7, #1 */
    }},
};
