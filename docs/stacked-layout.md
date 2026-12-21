# Stacked 2+1 layout (opt-in)

One Windows computer has two displays, the second directly **above** its primary. The other
computer has one display beside the primary. DeskHop firmware only: nothing is installed on
either computer, and the Windows display arrangement stays as it is.

```
         .---------.
         |  upper  |   output A, screen 2 (relative HID)
         '---------'
.-----.  .---------.
|  B  |  | primary |   output A, screen 1 (absolute HID)
'-----'  '---------'
```

| From      | Exit   | Lands on                                         | Keyboard and mouse go to |
|-----------|--------|--------------------------------------------------|--------------------------|
| A primary | top    | A upper, bottom edge, same horizontal position   | A                        |
| A upper   | bottom | A primary, top edge, same horizontal position    | A                        |
| A primary | left   | B, right edge, same vertical position            | B                        |
| B         | right  | A primary, left edge, same vertical position     | A                        |

Every other edge is a wall. Left from the upper display never reaches B.

The mirror image (B on the right) works too: the output position setting (`pos`) decides which
horizontal edge leads to the other computer, exactly as in stock firmware.

## Build

The layout is a build flag. Without it the firmware is v0.80 plus one fix that both builds carry:
keyboard reports shorter than 8 bytes are accepted in report protocol. The Logitech G600 sends its
side-button keystrokes that way (report ID, modifiers, 5 keys), and v0.80 dropped them.

A stacked build reports version **v0.801** (internally 901). That shows in the config page, and
it has to be higher than what the other board runs: a board only copies a new image to the other
board when the image's version is higher. A stacked build still marked v0.80 updates only the
board it was copied to.

```sh
cmake -S . -B build-stacked -DDH_LAYOUT_STACKED=ON
cmake --build build-stacked
# build-stacked/deskhop.uf2
```

Or with the project's container: `docker compose -f misc/docker.yml run --rm build_container sh -c
'cmake -S . -B build-stacked -DDH_LAYOUT_STACKED=ON && cmake --build build-stacked'`.

Optional defines: set them in `src/include/user_config.h`. Passing them in `CMAKE_C_FLAGS` does not
work, because `CMakeLists.txt` overwrites that variable.

| Define                   | Default    | Meaning                                                            |
|--------------------------|------------|--------------------------------------------------------------------|
| `DH_STACKED_OUTPUT`      | `OUTPUT_A` | The output with the upper display                                  |
| `DH_STACKED_UPPER_X_PCT` | `100`      | Scale of the upper display's position estimate, horizontal         |
| `DH_STACKED_UPPER_Y_PCT` | `100`      | Same, vertical                                                     |
| `DH_STACKED_HOLDOFF_MS`  | `150`      | After a switch, exits on the other axis are ignored this long      |

## Settings it expects

No new settings and no change to the saved configuration format: a saved v0.80 configuration
is kept when you flash this build.

- The layout comes from the build, not from saved settings: output A always has the upper
  display and B is always one screen, whatever the screen counts say. Each board keeps its own
  saved settings and the config page shows only the keyboard's board, so the build doesn't rely
  on them. Set A to 2 screens anyway, for clarity.
- Position: A Right, B Left (the defaults), or mirrored.
- Windows on A: the lower display is the **primary** ("Make this my main display"), and the
  upper display is arranged directly above it, touching its top edge.

## How it works, and why the upper display is different

Stock DeskHop sends **absolute** mouse reports. Windows maps those to the **primary display
only** (README, Shortcomings), so absolute reports can never put the cursor on the upper display.

The upper display is reached the way stock firmware reaches extra Windows screens, with the
second (relative) mouse interface:

1. Moving up past the primary's top edge: the report for that movement is still absolute and
   leaves the cursor on the primary's top edge, at the current horizontal position. The firmware
   then switches to relative reports for output A (screen index 2).
2. Relative reports move the Windows cursor from there, across the shared edge, onto the upper
   display. Windows handles the crossing and all movement on the upper display, so nothing snaps
   back to the primary while you stay up there.
3. Meanwhile the firmware keeps an **estimate** of the position on the upper display, using the
   output's mouse speed. When the estimate passes the upper display's bottom edge, the firmware
   goes back to absolute reports. The next report places the cursor on the primary's top edge at
   the estimated horizontal position.

Keyboard focus only changes on the two horizontal routes. Vertical moves stay on A.

### The limit: the estimate can drift

The firmware cannot see where Windows draws the cursor. On the upper display Windows applies its
own pointer speed (and "Enhance pointer precision", if on), so the estimate and the real cursor
drift apart. You see the drift once, when you come back down:

- Estimate ahead of the cursor: the cursor jumps from somewhere low on the upper display to the
  primary's top edge.
- Estimate behind: the cursor crosses onto the primary in relative mode, keeps moving down, then
  jumps back up to the primary's top edge once the estimate catches up.
- Horizontal drift shows up as a sideways jump on the same return.

Two things keep it bounded:

- The **top edge of the upper display** is a wall for both Windows and the firmware, so touching
  it resynchronises the vertical estimate. Left and right edges do the same horizontally when the
  upper display has the same width and alignment as the primary.
- Every return to the primary, every host switch and leaving gaming mode returns to absolute
  reports, so nothing accumulates across trips.

Other consequences:

- If the cursor is outside the span the two displays share (for example, a narrower upper display
  and the cursor near the primary's left edge), Windows has nowhere to move it up. The firmware
  still counts as "upper" until you move down again, which brings both back in step.
- Slow mouse mode (Right Ctrl + Right Alt) does not slow the cursor on the upper display: Windows
  moves it from the raw relative reports. Stock behaviour for extra Windows screens.
- To get exact tracking without drift, Windows would have to report the cursor position, which
  needs software on the desktop. That is out of scope for a firmware-only build. If needed, a
  small helper on the personal desktop only could do it; nothing would be needed on B.

### Calibration (optional)

Start with the defaults. If the return from the upper display jumps noticeably:

1. Move to the upper display and touch its top edge (this resets the vertical estimate).
2. Move straight down slowly and watch where the cursor lands on the primary.
3. It jumps down from inside the upper display: the estimate is too fast. Lower
   `DH_STACKED_UPPER_Y_PCT` (try steps of 10).
4. It dips into the primary and then jumps back up: too slow. Raise it.
5. Same for sideways jumps with `DH_STACKED_UPPER_X_PCT`, touching the upper display's left or
   right edge first.

With "Enhance pointer precision" on, Windows speed depends on how fast you move, so no single
value is exact. Turning it off on the desktop makes calibration hold at every speed.

Starting values for Windows pointer speed 10 (the middle notch) with "Enhance pointer precision"
off, where Windows moves one pixel per mouse count:

- `DH_STACKED_UPPER_X_PCT = 100 x 32768 / (speed X x primary width in pixels)`
- `DH_STACKED_UPPER_Y_PCT = 100 x 32768 / (speed Y x upper height in pixels)`

For example, speed 16/28 with 2560 x 1440 displays gives 80 and 81.

## Switching rules

- **One exit per report.** At a corner, the horizontal edge is tried first, then the vertical one.
  A wall never hides an exit: up-right in the primary's top-right corner goes up.
- **Hold-off.** For `DH_STACKED_HOLDOFF_MS` after a switch, an exit on the other axis is ignored,
  so one diagonal movement from B's top-right corner lands on the primary and does not continue
  straight on to the upper display. Reversing on the same axis is allowed at once.
- **Resting is not moving.** Only movement that pushes past an edge switches.
- **Mouse button held.** Every exit is a wall while a button is held (as stock firmware does for
  host switches). A press must be released on the same HID interface that saw it, or Windows may
  keep it pressed. To move a window between the desktop displays, use Win + Shift + Up/Down.
- **Jump threshold** applies to host switches only, as in stock.

## Hotkeys and modes

All stock hotkeys are unchanged.

- **Left Ctrl + Caps Lock** (manual output switch): also returns A to its primary display with
  absolute reports. The next movement on A places the cursor on the primary. Use it as the escape
  hatch if the cursor ever seems lost on the upper display: switch twice.
- **Right Ctrl + K** (switch lock): every edge is a wall.
- **Left Ctrl + Right Shift + G** (gaming mode): relative pass-through, no automatic switching, as
  stock. Manual switching still works. Leaving gaming mode returns A to its primary and centres
  the cursor there on the next movement.
- **Left Ctrl + Right Shift + C + O** (config mode): unchanged.
- At boot, a screen index saved in flash is reset to the primary.

## Tests

`tests/host/run.sh` compiles the real `src/mouse.c` for the host with stubbed Pico SDK and TinyUSB
headers, three times: stock, stacked, and stacked with a calibrated estimate. It checks the HID
reports emitted (output, absolute or relative, axis and sign) and the logical state for: the four
routes, every wall, corners, the hold-off, resting at an edge, held buttons, manual switching,
switch lock, gaming mode entry and exit, boot reset, the stock horizontal layout, and ten
upper, primary, B, primary, upper loops at several display sizes and Windows pointer gains.

`tests/host/kbd_test.c` runs the real `hid_parser.c`, `hid_report.c` and `keyboard.c` on the
Logitech G600's keyboard descriptor, on board B: its 7-byte side-button reports reach board A,
a report cut short yields no stray keys, and boot protocol still needs 8 bytes.

The loops run against a **model** of Windows (absolute reports map to the primary, relative
reports move the cursor and stop at display edges). The model is not evidence that hardware
works. It shows the reports are consistent with the documented Windows behaviour, and it measures
the drift: return jumps of tens of pixels at default settings, a few pixels once calibrated,
and hundreds when Windows' gain is far from the estimate.

## On-device checklist

Back up first (see Recovery). Then, with the stacked build on both boards:

1. Ten times: upper, primary, B, primary, upper. Each step lands on the intended display.
2. Slow and fast crossings on all four routes. Note the size and direction of any jump on
   returning from the upper display.
3. From the upper display, push left and right hard: the cursor stays on A, keyboard stays on A.
4. Corners: up-right in the primary's top-right corner, up-left in its top-left corner, and
   up-right out of B's top-right corner (should stop on the primary).
5. Keyboard focus: type after each move. It follows only the A/B crossings.
6. Mouse buttons: click and drag on each display. Try to cross an edge with a button held
   (should be a wall), release, cross.
7. Wooting: typing, modifiers and lighting behave as on v0.80.
8. Gaming mode: enter, reach both desktop displays, Left Ctrl + Caps Lock to B and back, leave,
   check the cursor appears at the primary centre and the routes work again.
9. Sleep and wake each computer, unplug and replug the mouse: routes still work.
10. Settings: config mode still shows the saved values.

## Recovery and rollback

Before flashing:

- **Save the configuration.** Enter config mode (Left Ctrl + Right Shift + C + O), open
  `config.htm` from the DESKHOP drive in Chrome, connect, read the settings and write them down
  (or copy them from the page). Flashing does not erase them (same configuration version), but a
  note lets you restore them by hand.
- **Keep the official v0.80 image** (`deskhop.uf2` from the v0.80 release, SHA-256
  `167858a9e5d715d6104255fc74c1b282f3dc40bdb0fc85b73de2411e00fdabaa`).
- **Check how to reach the BOOTSEL button** on each board. An assembled case may not expose it;
  you may need to open the case for the last-resort method.

Flashing the stacked build:

1. With the keyboard working through DeskHop: Left Ctrl + Right Shift + C + O. The board the
   keyboard is plugged into appears as a drive called DESKHOP.
2. Copy the `.uf2` to it. The board verifies and flashes, then updates the other board. The LED
   blinks until both are done.
3. Check: config mode again, connect, read. "Running FW version" shows **v0.801** and "Running FW
   checksum" matches the one published with the build (the official v0.80 shows `7063859a`).
   The page reads the board the keyboard is on. The mouse logic runs on the board the mouse is
   on, so if the routes still behave like stock, plug the keyboard into the other board's port
   and check that one too.

Rolling back to v0.80: a board running a lower version copies the higher version from the other
board, so a board rolled back on its own is updated again within seconds. Put both boards in the
ROM bootloader first, then copy:

1. Left Shift + Right Shift + B: the board the keyboard is **not** on becomes a drive called
   RPI-RP2 on its computer.
2. Left Shift + Right Shift + A: the keyboard's board becomes RPI-RP2 on its computer.
3. Copy the official v0.80 `deskhop.uf2` to both drives. Each board reboots into v0.80.

If config mode is not reachable but the keyboard works, use the same two hotkeys and copy the
`.uf2` to each RPI-RP2 drive.

Last resort (always works, needs the button): unplug the board, hold its BOOTSEL button while
plugging it back in, copy the `.uf2` to RPI-RP2. Repeat for the other board.

If settings are lost: Right Shift + F12 + D erases the saved configuration (defaults return);
then set screen counts, OS and positions again in config mode.
