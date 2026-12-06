# Speed Boost

A RepriseOS extension with speed settings for the iPod classic. Every setting is **Stock (off)
by default** and changes only RAM, never the drive. The file is `speed-boost.rvx`.

Needs RepriseOS 0.5.0 or later (RVX API 2.4).

**Upgrading from 0.4.0 or earlier** (file `flash-mode.rvx`, the old Flash Mode): delete
`flash-mode.rvx` from `Reprise/Extensions` before adding `speed-boost.rvx`. Both patch the same
places, so RepriseOS would refuse whichever loads second. Settings don't carry over (they're
filed under the id), so set them again.

**Settings → About → Speed Boost**

Every setting has the same four levels: **Stock · Fast · Faster · Fastest**. Each setting opens a
choice screen; the pane beside it says what the highlighted level does.

| Setting | Levels | What it does | Applies |
|---|---|---|---|
| **Wheel Response** | Stock · Fast · Faster · Fastest | How much of each swipe's start the wheel ignores: Fast starts a little sooner, Faster much sooner, Fastest moves on the first touch | Immediately |
| **Scroll Speed-up** | Stock · Fast · Faster · Fastest | How soon long lists speed up while you keep turning: after 250, 150 or 100 ms instead of 350 | Immediately |
| **Menu Animations** | Stock · Fast · Faster · Fastest | Menu slides and transitions 25% shorter, half as long, or practically instant | Immediately |
| **Reset to Stock** | | Puts all three back to Apple's settings | Immediately |

The pane of Settings → Speed Boost shows how many tweaks are on. If RepriseOS refuses one (another
extension patches the same instruction, say), that setting's pane says "RepriseOS Refused It" and
it stays stock; the others keep working.

Settings are saved to the drive only **when the iPod sleeps**. After changing one, hold
**Play/Pause** until the screen turns off before you restart, or the change is lost.

Speed Boost has no hooks or timers of its own: each setting only swaps instruction words while it
is above Stock, so sleep, the backlight and battery life are stock.

## How each works

All addresses are OSOS 2.0.5. Every patched word was checked against both the stock image and
the RepriseOS-patched image the iPod runs, and every new instruction was assembled with
`arm-elf-eabi-as`.

### Wheel Response

The wheel has 96 positions per turn. On finger lift, `Wheel_HandleInterrupt` arms a dead zone of
6 for the next touch (`0x0805f6c4: moveq r0, #6`). `InputWheel_AccumulateMotion` collects moves
smaller than that, and once they pass 3 positions it switches the dead zone off and **throws the
collected motion away**: about 15° of every slow swipe. The menus then still need 5 positions
for the first step.

| Level | Dead zone | Effect |
|---|---|---|
| Stock | 6 | Apple's behaviour |
| Fast | 4 | Medium-speed swipes register at once |
| Faster | 2 | Nearly every swipe registers at once |
| Fastest | 0 | Every movement counts from the start |

**Trade-off:** Apple added the dead zone because pressing Menu, Play or the skip buttons brushes
the wheel. At Faster or Fastest, a button press might occasionally move a list by one row.

### Scroll Speed-up

While you keep turning, `WheelAccumulator_AccumulateMotion` doubles the scroll multiplier every
**350 ms** (up to 16–64× depending on the screen). Fast makes that **250 ms**, Faster
**150 ms** and Fastest **100 ms**, by patching the two places that read the interval (`0x081b0d88`, `0x081b0dd0`). So
long lists like Songs reach full speed sooner. The first steps and the cap are unchanged.

### Menu Animations

Every timed animation on the iPod (menu slides and transitions, the old screen held behind
them during a slide, Cover Flow and more) is set up by one routine, `0x0815609c`. Its duration
(mostly 270 ms, some 350 or 200) sits in register `r7` from `0x081560c0` only. Speed Boost
changes that one instruction, so **every animation scales by the same amount** and paired
animations stay in step.

| Level | Patch at `0x081560c0` | 270 ms becomes |
|---|---|---|
| Fast | `mov r7,r2` → `sub r7,r2,r2,lsr #2` (¾) | 203 ms |
| Faster | `mov r7,r2` → `sub r7,r2,r2,lsr #1` (½, rounded up) | 135 ms |
| Fastest | `mov r7,r2` → `mov r7,#1` | 1 ms (every animation) |

The duration must never become 0: the routine divides by it (`0x0802c90c`, 65 × the duration),
and that division jumps wild on 0. Fast and Faster keep 1 as 1. Apple passes a duration of 1 from
two places, so a plain quarter (`lsr #2`) would make those 0; Fastest sets every animation to 1 ms
instead, which is never 0.

0.4.0–0.5.1 patched only the menu animation builder (`0x081769b8`). The old screen held in the
background still took 270 ms, so after a short slide it briefly flashed back on top of the new
one. 0.5.2 fixes that.

### Music Buffer (removed in 0.6.0)

Up to 0.5.4 Music Buffer capped Apple's hard-drive-sized music read-ahead on SD or SSD mods.
From RepriseOS 0.5.0 the system does this itself: on flash it keeps 24 MiB of the heap free
for browsing and sizes the read-ahead to match. It also holds the read-ahead hooks Music
Buffer used, so Speed Boost 0.6.0 leaves them alone. Earlier versions conflict with
RepriseOS 0.5.0 and don't load.

## Known issue

One **OS PANIC (data abort, PC 08060730)** happened on launching the game Phase, the first run
of 0.3.0. It didn't repeat with the same settings. The cause isn't known yet: it could be
Speed Boost, Lock Screen or the firmware. Report any repeat with a photo of the panic screen.

## Recovery

1. Restart with **Menu + Select**.
2. If needed, enter **disk mode**: restart, and when the Apple logo appears hold **Select +
   Play**.
3. Delete `speed-boost.rvx` from `Reprise/Extensions`, empty the Trash, and eject.

## Build and test

```
make SDK=$HOME/toolchains/rvx-sdk-2.4 PYTHON=/opt/homebrew/opt/python@3.14/bin/python3.14 CROSS_COMPILE=$HOME/toolchains/rockbox-arm/bin/arm-elf-eabi-
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$HOME/toolchains/rvx-sdk-2.4 test_tweaks.c tweaks.c -o build/test-tweaks && build/test-tweaks
```

The SDK is the RVX SDK 2.4 (in the RepriseOS 0.5.0 release as
`repriseos-rvx-sdk-2.4.0.tar.gz`). The packer warns that the four raw sites could be core sites. That's a suggestion for RepriseOS
upstream, not an error.

## Changes

- **0.6.0**: built for RepriseOS 0.5.0 (RVX API 2.4). Music Buffer is removed: RepriseOS now
  sizes the music buffer itself and holds its hooks, so 0.5.4 conflicted and didn't load. Each
  setting opens a choice screen with a line per level, every setting has the same four levels
  (Stock, Fast, Faster, Fastest; Scroll Speed-up and Menu Animations gain Fastest), Reset to Stock is new, and Diagnostics
  (with its refresh timer and sleep hooks) is gone.
- **0.5.4**: the main screen holds only the four settings; the status rows moved to Diagnostics.
- **0.5.3**: a Settings icon (a speedometer, `assets/render.py`).
- **0.5.2**: Menu Animations scales every animation at its single setup point, fixing the old
  screen flashing back. Frees one raw site.
- **0.5.1**: Check rows and a live Dead zone readout.
- **0.5.0**: id and file renamed from `flash-mode` to `speed-boost`. Saved settings reset.
- **0.4.0**: Wheel Response levels (replacing Quick Wheel), Scroll Speed-up and Menu Animations.
- **0.3.0**: renamed Speed Boost; Quick Wheel.
- **0.2.0**: Music Buffer 6 MiB.
- **0.1.0**: Flash Mode: Off, 12 MiB and 8 MiB.
