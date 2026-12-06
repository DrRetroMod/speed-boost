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
 *     degrees of every slow start. Light 4, Quick 2, Instant 0.
 *   Scroll Speed-up: WheelAccumulator_AccumulateMotion doubles the scroll
 *     multiplier every interval (350 ms in every accelerating list) while you
 *     turn. Faster 250 ms, Fastest 150 ms (0x081b0d88, 0x081b0dd0).
 *   Menu Animations: every timed animation object (UI slides and
 *     transitions, the old screen held behind them, Cover Flow, ...) is set
 *     up by 0x0815609c, where the duration (mostly 270 ms) sits in r7 from
 *     0x081560c0 only. Fast 3/4, Faster 1/2 rounded up (1 and 0 stay as
 *     they are). All scale alike, so paired animations stay in step.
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

/* The block cache object (BlockCache points at it): block bytes at +0x30
 * and total blocks at +0x34, as BlockCache_GetBlockBytes and
 * BlockCache_GetTotalBlocks read them. */
#define CACHE_BLOCK_BYTES 0x30
#define CACHE_TOTAL_BLOCKS 0x34

/* Key 1 was Music Buffer (to 0.5.4) and key 2 0.3.0's Quick Wheel bool: never
 * reuse them. */
enum { KEY_WHEEL = 3, KEY_ACCEL = 4, KEY_ANIM = 5 };

static const char *const wheel_labels[] = {"Stock", "Light", "Quick", "Instant"};
static const char *const accel_labels[] = {"Stock", "Faster", "Fastest"};
static const char *const anim_labels[] = {"Stock", "Fast", "Faster"};

static const struct rv_setting settings[] = {
    RV_SETTING_LABELLED(KEY_WHEEL, "Wheel Response", 0, wheel_labels),
    RV_SETTING_LABELLED(KEY_ACCEL, "Scroll Speed-up", 0, accel_labels),
    RV_SETTING_LABELLED(KEY_ANIM, "Menu Animations", 0, anim_labels),
};

static const uint16_t tweak_keys[TWEAK_COUNT] = {
    [TWEAK_WHEEL] = KEY_WHEEL,
    [TWEAK_ACCEL] = KEY_ACCEL,
    [TWEAK_ANIM] = KEY_ANIM,
};

/* The Diagnostics screen's refresh timer, armed only while it is open. */
static struct rv_timer *refresh;

/* Sleep_Idle and Sleep_Request: stand the timer down before the iPod sleeps,
 * so sleep, wake and the backlight behave exactly as stock. Nothing is
 * restarted on waking; Diagnostics refreshes again when it is next opened. */
static uint32_t on_sleep(uint32_t mode_arg, const void *next)
{
    rv_timer_cancel(self, &refresh);
    return rv_hook_next(next, mode_arg, 0, 0, 0, 0, 0);
}

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_Sleep_Idle_call, on_sleep),
    RV_HOOK_FILTER(RV_SITE_Sleep_Request_call, on_sleep),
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

/* ---- Screen ---------------------------------------------------------------- */

static uint32_t cache_bytes(void)
{
    uintptr_t cache = (uintptr_t)BlockCache;
    if (!cache)
        return 0;
    return *(const volatile uint32_t *)(cache + CACHE_BLOCK_BYTES) *
           *(const volatile uint32_t *)(cache + CACHE_TOTAL_BLOCKS);
}

static void fmt_mib(char *out, uint32_t size, const char *name, uint32_t bytes)
{
    uint32_t tenths = ((bytes >> 10) * 10 + 512) >> 10;
    rv_format(out, size, "%s: %lu.%lu MiB", name, (unsigned long)(tenths / 10),
              (unsigned long)(tenths % 10));
}

static char t_cache[32], t_problems[48];

static const char *cache_row(const struct rv_context *ctx)
{
    (void)ctx;
    fmt_mib(t_cache, sizeof t_cache, "Disk cache", cache_bytes());
    return t_cache;
}

/* "Problems: none", or the first tweak the core refused and why. */
static const char *problems_row(const struct rv_context *ctx)
{
    (void)ctx;
    for (int t = 0; t < TWEAK_COUNT; t++)
        if (tweak_error[t]) {
            rv_format(t_problems, sizeof t_problems, "%s failed (%d)", tweak_info[t].name,
                      tweak_error[t]);
            return t_problems;
        }
    return "Problems: none";
}

/* ---- Live checks (read-only) -------------------------------------------- */

/* The word at a raw site, read straight from memory. */
static uint32_t site_word(int site)
{
    return *(const volatile uint32_t *)(uintptr_t)site_info[site].address;
}

/* "<name>: patched" when every word of the bound level is in memory,
 * "stock" when the stock words are, else the word found at the first site. */
static char t_check[TWEAK_COUNT][40];

static const char *check_text(int t)
{
    const struct level *lv = &tweak_info[t].levels[bound_level[t]];
    int patched = 1, stock = 1, first = -1;
    /* Every site any level of this tweak uses. */
    for (int s = 0; s < SITE_COUNT; s++) {
        int used = 0;
        for (int l = 1; l < tweak_info[t].level_count; l++)
            for (int q = 0; q < MAX_PATCHES; q++)
                used |= tweak_info[t].levels[l].patches[q].site == s;
        if (!used)
            continue;
        if (first < 0)
            first = s;
        uint32_t w = site_word(s);
        uint32_t want = site_info[s].stock;
        for (int q = 0; q < MAX_PATCHES; q++)
            if (lv->patches[q].site == s)
                want = lv->patches[q].word;
        patched &= w == want;
        stock &= w == site_info[s].stock;
    }
    static const char *const short_names[TWEAK_COUNT] = {"Wheel", "Speed-up", "Animations"};
    if (bound_level[t] && patched)
        rv_format(t_check[t], sizeof t_check[t], "%s: patched", short_names[t]);
    else if (!bound_level[t] && stock)
        rv_format(t_check[t], sizeof t_check[t], "%s: stock", short_names[t]);
    else
        rv_format(t_check[t], sizeof t_check[t], "%s: %08lx?", short_names[t],
                  (unsigned long)(first >= 0 ? site_word(first) : 0));
    return t_check[t];
}

static const char *check_wheel(const struct rv_context *ctx)
{
    (void)ctx;
    return check_text(TWEAK_WHEEL);
}

static const char *check_accel(const struct rv_context *ctx)
{
    (void)ctx;
    return check_text(TWEAK_ACCEL);
}

static const char *check_anim(const struct rv_context *ctx)
{
    (void)ctx;
    return check_text(TWEAK_ANIM);
}

/* WheelState+4: the dead zone the wheel uses now. Wheel_HandleInterrupt sets
 * it on finger lift; InputWheel_AccumulateMotion zeroes it once a swipe gets
 * going. So with the finger off it shows the level's value (Stock 6). */
static char t_zone[32];

static const char *zone_row(const struct rv_context *ctx)
{
    (void)ctx;
    rv_format(t_zone, sizeof t_zone, "Dead zone now: %lu",
              (unsigned long)*(const volatile uint32_t *)((uintptr_t)WheelState + 4));
    return t_zone;
}

static void tick(void *arg)
{
    (void)arg;
    rv_ui_refresh(self, "diagnostics");
}

static void opened(const struct rv_context *ctx)
{
    (void)ctx;
    rv_timer_cancel(self, &refresh);
    refresh = rv_timer_start(self, 500, 1, tick, NULL);
}

static void closed(const struct rv_context *ctx)
{
    (void)ctx;
    rv_timer_cancel(self, &refresh);
}

static const char *pane_row(const struct rv_context *ctx)
{
    (void)ctx;
    int on = 0;
    for (int t = 0; t < TWEAK_COUNT; t++)
        on |= bound_level[t] != 0;
    return on ? "On" : "Off";
}

/* The main screen: the three settings, then the way into Diagnostics. */
static const struct rv_row rows[] = {
    RV_ROW_SETTING("Wheel Response", KEY_WHEEL),
    RV_ROW_SETTING("Scroll Speed-up", KEY_ACCEL),
    RV_ROW_SETTING("Menu Animations", KEY_ANIM),
    RV_ROW_PUSH("Diagnostics", "diagnostics"),
};

/* Read-only status, refreshed every half second while open. */
static const struct rv_row diagnostic_rows[] = {
    {.label = "Problems", .kind = RV_ROW_KIND_INFO, .text = problems_row},
    {.label = "Disk Cache", .kind = RV_ROW_KIND_INFO, .text = cache_row},
    {.label = "Check Wheel", .kind = RV_ROW_KIND_INFO, .text = check_wheel},
    {.label = "Dead Zone", .kind = RV_ROW_KIND_INFO, .text = zone_row},
    {.label = "Check Speed-up", .kind = RV_ROW_KIND_INFO, .text = check_accel},
    {.label = "Check Animations", .kind = RV_ROW_KIND_INFO, .text = check_anim},
};

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST("flash", "Speed Boost", rows, .bitmap = RV_BITMAP("settings-speed-boost")),
    RV_SCREEN_LIST("diagnostics", "Diagnostics", diagnostic_rows,
                   .bitmap = RV_BITMAP("settings-speed-boost"), .opened = opened,
                   .closed = closed),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_ABOUT, RV_ROW_PUSH("Speed Boost", "flash"),
                  .pane = RV_PANE(.caption_text = pane_row,
                                  .bitmap = RV_BITMAP("settings-speed-boost"))),
};

static void setting_changed(uint16_t key)
{
    (void)key;
    for (int t = 0; t < TWEAK_COUNT; t++)
        apply_tweak(t, rv_setting_get_int(self, tweak_keys[t]));
}

static void unload(void)
{
    rv_timer_cancel(self, &refresh);
    /* The core unbinds them too; this keeps the order explicit. */
    for (int t = 0; t < TWEAK_COUNT; t++)
        if (bound_level[t])
            unbind_level(t, bound_level[t]);
}

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_HOOKS(hooks),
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
