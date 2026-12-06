/* SPDX-License-Identifier: GPL-3.0-only */

/* Speed Boost (id speed-boost; 0.1-0.4 were id flash-mode, whose saved settings don't carry over):
 * speed settings for an iPod classic on RepriseOS. Every one is off (Stock)
 * by default and changes RAM only.
 *
 * Music Buffer (0.5.4 and earlier) is gone: from RepriseOS 0.5.0 the core
 * sizes the block cache and the music read-ahead itself (payload/rvx/
 * memory.c) and holds both read-ahead sites, so no extension can bind them.
 *
 * ---- Raw word patches (tweaks.c has every word, the manifest every site) ----
 * Bound only while their setting is above Stock; unbinding writes Apple's
 * word back, so Stock is exactly stock. They apply at once.
 *   Wheel Response: Wheel_HandleInterrupt arms a dead zone of 6 on finger
 *     lift (0x0805f6c4). InputWheel_AccumulateMotion collects smaller moves
 *     and, once past 3 of the wheel's 96 positions, discards them: ~15
 *     degrees of every slow start. Fast 4, Faster 2, Fastest 0.
 *   Scroll Speed-up: WheelAccumulator_AccumulateMotion doubles the scroll
 *     multiplier every interval (350 ms in every accelerating list) while you
 *     turn. Fast 250 ms, Faster 150 ms, Fastest 100 ms (0x081b0d88, 0x081b0dd0).
 *   Menu Animations: every timed animation object (UI slides and
 *     transitions, the old screen held behind them, Cover Flow, ...) is set
 *     up by 0x0815609c, where the duration (mostly 270 ms) sits in r7 from
 *     0x081560c0 only. Fast 3/4, Faster 1/2 rounded up, Fastest 1 ms (never 0:
 *     the duration is a divisor). All scale alike, so paired animations stay in step.
 *
 * Settings are stored by the core, which writes them to disk before sleep. */

#include "osos-2.0.5.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_menus.h"
#include "rv_sites.h"
#include "rv_ui.h"
#include "tweaks.h"

static rv_extension_handle self;

/* Key 1 was Music Buffer (to 0.5.4) and key 2 0.3.0's Quick Wheel bool: never
 * reuse them. */
enum { KEY_WHEEL = 3, KEY_ACCEL = 4, KEY_ANIM = 5 };

static const char *const wheel_labels[] = {"Stock", "Fast", "Faster", "Fastest"};
static const char *const accel_labels[] = {"Stock", "Fast", "Faster", "Fastest"};
static const char *const anim_labels[] = {"Stock", "Fast", "Faster", "Fastest"};

/* Every setting has the same four levels: Stock, Fast, Faster, Fastest. One line
 * per level, in the choice screen's pane and the row's pane. */
static const char *const wheel_captions[] = {"Apple's Setting", "Starts a Little Sooner",
                                             "Starts Much Sooner", "Moves on First Touch"};
static const char *const accel_captions[] = {"Apple's Setting", "Speeds Up a Bit Sooner",
                                             "Speeds Up Much Sooner", "Speeds Up Right Away"};
static const char *const anim_captions[] = {"Apple's Setting", "Slides 25% Shorter",
                                            "Slides Half as Long", "Practically Instant"};

static const struct rv_setting settings[] = {
    RV_SETTING_CHOICE(KEY_WHEEL, "Wheel Response", 0, wheel_labels, .captions = wheel_captions),
    RV_SETTING_CHOICE(KEY_ACCEL, "Scroll Speed-up", 0, accel_labels, .captions = accel_captions),
    RV_SETTING_CHOICE(KEY_ANIM, "Menu Animations", 0, anim_labels, .captions = anim_captions),
};

static const uint16_t tweak_keys[TWEAK_COUNT] = {
    [TWEAK_WHEEL] = KEY_WHEEL,
    [TWEAK_ACCEL] = KEY_ACCEL,
    [TWEAK_ANIM] = KEY_ANIM,
};

/* ---- Raw word patches ---------------------------------------------------- */

/* The hooks each level binds; they must outlive their binding. UI task only. */
static struct rv_hook patch_hooks[TWEAK_COUNT][MAX_LEVELS][MAX_PATCHES];
static int bound_level[TWEAK_COUNT]; /* 0: nothing bound */
static int tweak_error[TWEAK_COUNT]; /* the refusal when a level failed */

static void build_hooks(void)
{
    for (int t = 0; t < TWEAK_COUNT; t++)
        for (int l = 0; l < MAX_LEVELS; l++)
            for (int p = 0; p < MAX_PATCHES; p++) {
                const struct patch *src = &tweak_info[t].levels[l].patches[p];
                struct rv_hook *h = &patch_hooks[t][l][p];
                if (src->site < 0)
                    continue;
                h->site = RV_RAW_SITE((uint32_t)src->site);
                h->word = src->word;
                h->mode = RV_HOOK_MODE_REPLACE;
            }
}

/* Unbinds a level's patches, last first. */
static void unbind_level(int t, int l)
{
    for (int p = MAX_PATCHES - 1; p >= 0; p--)
        if (tweak_info[t].levels[l].patches[p].site >= 0)
            rv_hook_unbind(self, &patch_hooks[t][l][p]);
}

static void apply_tweak(int t, int level)
{
    if (level < 0 || level >= tweak_info[t].level_count)
        level = 0;
    if (level == bound_level[t] && !tweak_error[t])
        return;
    if (bound_level[t])
        unbind_level(t, bound_level[t]);
    bound_level[t] = 0;
    tweak_error[t] = 0;
    if (!level)
        return;
    for (int p = 0; p < MAX_PATCHES; p++) {
        if (tweak_info[t].levels[level].patches[p].site < 0)
            continue;
        int r = rv_hook_bind(self, &patch_hooks[t][level][p]);
        if (r != RV_OK && r != RV_ALREADY_BOUND) {
            /* Undo what this level bound so far: all or nothing. */
            for (int q = p - 1; q >= 0; q--)
                if (tweak_info[t].levels[level].patches[q].site >= 0)
                    rv_hook_unbind(self, &patch_hooks[t][level][q]);
            tweak_error[t] = r;
            return;
        }
    }
    bound_level[t] = level;
}

/* ---- Menu ------------------------------------------------------------------ */

static const char *const *const tweak_captions[TWEAK_COUNT] = {
    [TWEAK_WHEEL] = wheel_captions,
    [TWEAK_ACCEL] = accel_captions,
    [TWEAK_ANIM] = anim_captions,
};

/* A row's pane: what its level does, or that RepriseOS refused it (the
 * setting then stays stock; the others keep working). */
static const char *tweak_caption(int t)
{
    if (tweak_error[t])
        return "RepriseOS Refused It";
    return tweak_captions[t][bound_level[t]];
}

static const char *wheel_pane(const struct rv_context *ctx)
{
    (void)ctx;
    return tweak_caption(TWEAK_WHEEL);
}

static const char *accel_pane(const struct rv_context *ctx)
{
    (void)ctx;
    return tweak_caption(TWEAK_ACCEL);
}

static const char *anim_pane(const struct rv_context *ctx)
{
    (void)ctx;
    return tweak_caption(TWEAK_ANIM);
}

/* Settings > Speed Boost's pane: how many tweaks are on. */
static char t_summary[24];

static const char *summary_pane(const struct rv_context *ctx)
{
    (void)ctx;
    int on = 0;
    for (int t = 0; t < TWEAK_COUNT; t++) {
        if (tweak_error[t])
            return "Something Was Refused";
        on += bound_level[t] != 0;
    }
    if (!on)
        return "All Stock";
    rv_format(t_summary, sizeof t_summary, on == 1 ? "%d Tweak On" : "%d Tweaks On", on);
    return t_summary;
}

static void reset_all(const struct rv_context *ctx)
{
    (void)ctx;
    for (int t = 0; t < TWEAK_COUNT; t++)
        rv_setting_set_int(self, tweak_keys[t], 0);
}

static const struct rv_row rows[] = {
    RV_ROW_SETTING("Wheel Response", KEY_WHEEL),
    RV_ROW_SETTING("Scroll Speed-up", KEY_ACCEL),
    RV_ROW_SETTING("Menu Animations", KEY_ANIM),
    RV_ROW_ACTION("Reset to Stock", reset_all),
};

static const struct rv_pane panes[] = {
    {.caption_text = wheel_pane, .bitmap = RV_BITMAP("settings-speed-boost")},
    {.caption_text = accel_pane, .bitmap = RV_BITMAP("settings-speed-boost")},
    {.caption_text = anim_pane, .bitmap = RV_BITMAP("settings-speed-boost")},
    {.caption = "Back to Apple's Settings", .bitmap = RV_BITMAP("settings-speed-boost")},
};

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST_PANES("flash", "Speed Boost", rows, panes),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_ABOUT, RV_ROW_PUSH("Speed Boost", "flash"),
                  .pane = RV_PANE(.caption_text = summary_pane,
                                  .bitmap = RV_BITMAP("settings-speed-boost"))),
};

static void setting_changed(uint16_t key)
{
    (void)key;
    /* Each change binds or unbinds patch words: no hooks, timers or polling
     * otherwise, so sleep and battery are stock. */
    for (int t = 0; t < TWEAK_COUNT; t++)
        apply_tweak(t, rv_setting_get_int(self, tweak_keys[t]));
    rv_ui_refresh(self, NULL); /* the panes show the outcome */
}

static void unload(void)
{
    /* The core unbinds them too; this keeps the order explicit. */
    for (int t = 0; t < TWEAK_COUNT; t++)
        if (bound_level[t])
            unbind_level(t, bound_level[t]);
}

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
    .setting_changed = setting_changed,
    .unload = unload,
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle handle)
{
    self = handle;
    build_hooks();
    return &extension;
}
