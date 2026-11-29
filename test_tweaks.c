/* SPDX-License-Identifier: GPL-3.0-only */

/* Host tests of the patch tables:
 *   cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      test_tweaks.c tweaks.c -o build/test-tweaks && build/test-tweaks
 * The words themselves were checked with arm-elf-eabi-as; these tests check
 * the tables' shape and model what the animation patches compute. */

#include "tweaks.h"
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

/* The duration passed on after each Menu Animations level. */
static uint32_t anim(int level, uint32_t d)
{
    switch (level) {
    case 1:
        return d - (d >> 2); /* sub r7, r2, r2, lsr #2 */
    case 2:
        return d - (d >> 1); /* sub r7, r2, r2, lsr #1 */
    default:
        return d;
    }
}

int main(void)
{
    for (int t = 0; t < TWEAK_COUNT; t++) {
        const struct tweak_info *ti = &tweak_info[t];
        CHECK(ti->level_count >= 2 && ti->level_count <= MAX_LEVELS, "%s levels", ti->name);
        /* Stock patches nothing. */
        for (int p = 0; p < MAX_PATCHES; p++)
            CHECK(ti->levels[0].patches[p].site < 0, "%s stock patches", ti->name);
        for (int l = 1; l < ti->level_count; l++) {
            int n = 0;
            for (int p = 0; p < MAX_PATCHES; p++) {
                const struct patch *pt = &ti->levels[l].patches[p];
                if (pt->site < 0)
                    continue;
                n++;
                CHECK(pt->site < SITE_COUNT, "%s/%d site", ti->name, l);
                CHECK(pt->word != site_info[pt->site].stock, "%s/%d changes nothing",
                      ti->name, l);
                /* Every word stays an unconditional or EQ data-processing op. */
                CHECK((pt->word >> 26 & 3) == 0, "%s/%d not data processing", ti->name, l);
            }
            CHECK(n > 0, "%s/%d patches nothing", ti->name, l);
        }
    }
    /* The dead zone patch keeps Apple's condition (EQ) and register. */
    for (int l = 1; l < 4; l++) {
        uint32_t w = tweak_info[TWEAK_WHEEL].levels[l].patches[0].word;
        CHECK((w & 0xffffff00u) == (site_info[SITE_WHEEL_DEADZONE].stock & 0xffffff00u),
              "wheel %d form", l);
    }
    CHECK((tweak_info[TWEAK_WHEEL].levels[3].patches[0].word & 0xff) == 0, "instant 0");

    /* Animation durations: shorter, never 0 from a nonzero duration. */
    const uint32_t durations[] = {0, 1, 2, 3, 200, 270, 350, 1000};
    for (unsigned i = 0; i < sizeof durations / sizeof *durations; i++) {
        uint32_t d = durations[i];
        for (int l = 1; l <= 2; l++) {
            CHECK(anim(l, d) <= d, "anim %d grows %u", l, d);
            CHECK(!d || anim(l, d) > 0, "anim %d zeroes %u", l, d);
        }
    }
    CHECK(anim(1, 270) == 203 && anim(2, 270) == 135, "270");
    CHECK(anim(2, 350) == 175 && anim(2, 1) == 1 && anim(2, 0) == 0, "faster edges");

    if (failures)
        fprintf(stderr, "%d failure(s)\n", failures);
    else
        puts("tweaks: all tests passed");
    return failures != 0;
}
