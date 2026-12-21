# Touch screen (Nextion) for the Nucleo-F446RE

The Nucleo build can show the bootloader's state on a **Nextion 7" Intelligent touch screen** and take three commands from it: **ARM TRIAL**, **SWITCH** and **RESET**. The screen is optional. Without it the project works exactly the same through the serial log and the **B1** button.

This page covers everything needed to rebuild the screen from nothing: wiring, the screen project, the exact settings, the messages in both directions, and what goes wrong.

![status page](nextion/art/preview_status_page.png)
![memory page](nextion/art/preview_memory_page.png)

*(The numbers in these pictures are samples. The board sends the real ones.)*

**Tested with:** Nextion `NX8048P070` (7", 800 x 480, Intelligent series). The firmware code does not depend on the exact model, but the object positions below are for 800 x 480.

## 1. What the screen does

| Page | Shows | Buttons |
|---|---|---|
| **Status** (page 0) | `CONFIRMED A` or `TRIAL B` (top right), the firmware version in slot A and slot B, "Running: A   Trials left: -", a bar for the 5-second "am I healthy" wait | **MEMORY** (opens page 1), **ARM TRIAL**, **SWITCH**, **RESET** |
| **Memory** (page 1) | Bootloader, slot A, slot B and RAM as "used / total KB" with a bar each | **BACK** (opens page 0) |

What each button does when pressed:

| Button | Action |
|---|---|
| **ARM TRIAL** | Checks the other slot with the same 6-step test the bootloader uses. If it passes, the other slot is put on trial (3 attempts) and the board restarts. |
| **SWITCH** | Same check, then makes the other slot the confirmed one and restarts. No trial. |
| **RESET** | Restarts the board. The same slot comes back. |

ARM and SWITCH are refused, with a message in the "Running / Trials left" line for 4 seconds, if:

- the running slot is still on trial: `Wait: slot still on trial`
- the other slot fails the check: `Slot B is bad (code N)`, where N is the verification code from the main README
- the boot info could not be saved: `Flash write failed`

## 2. Wiring

Use **USART6** on the Nucleo. All voltages are 3.3 V logic. The screen itself needs 5 V.

| Screen wire | Nucleo pin | Where on the board |
|---|---|---|
| RX | **PC6** (USART6 TX) | Morpho header CN10, pin 4 (second row from the top, outer column) |
| TX | **PC7** (USART6 RX) | The socket marked **D9** on the Arduino header (CN5) |
| GND | **GND** | Any GND pin on the Nucleo, **and** the screen's supply ground |
| 5 V | separate 5 V supply | Not the Nucleo (see below) |

Two wires cross: the screen's RX goes to the Nucleo's TX, and the screen's TX goes to the Nucleo's RX.

**Power.** A 7" Nextion can draw 500 mA or more when the backlight is bright and the touch panel is in use. Use a separate 5 V supply of at least 1 A with a short, thick cable, and join its ground to a Nucleo GND pin. A weak supply makes the screen restart when touched, which looks like random garbage on the serial line.

**Pins already used by the board** (do not connect anything else): PA2 and PA3 (the USB virtual COM port), PA5 (LD2), PC13 (B1), PA13 and PA14 (the debugger).

## 3. Building the screen project

You need the **Nextion Editor** (free, from Nextion's site). A ready-made project file is too large to keep in git (about 8 MB), so follow these steps or use the `.HMI` attached to the GitHub release, if there is one.

### 3.1 New project

1. **File, New**, choose the device `NX8048P070_011` (check the sticker on the back of your screen: `011C` is capacitive touch, `011R` is resistive), landscape, 800 x 480.
2. In the **Picture** panel, add the two backgrounds from [`nextion/art/`](nextion/art/), **in this order**:
   - picture ID **0**: `bg_lite.png`
   - picture ID **1**: `bg_memory_lite.png`

   To redraw them yourself: `python gen_art.py` in that folder (needs Pillow).
3. In **Fonts**, generate two fonts: font ID **0** at about 24 px high (labels and messages) and font ID **1** at about 56 px high (the version numbers). Any typeface works.

### 3.2 Page 0 (status)

Set the page's background to **image**, picture ID 0. Add these objects. The positions and sizes below line up with the drawing in `bg_lite.png`; the names and events are what the firmware depends on, the positions are only for looks. For every Text object set the background to **Crop image** with picture ID 0, so the picture shows through.

| Object | Type | x | y | w | h | Font | Notes |
|---|---|---|---|---|---|---|---|
| `tState` | Text | 600 | 12 | 176 | 32 | 0 | white text, right aligned, start text `BOOT` |
| `tVerA` | Text | 48 | 138 | 300 | 64 | 1 | white, start text `-` |
| `tVerB` | Text | 432 | 138 | 300 | 64 | 1 | white, start text `-` |
| `tTrial` | Text | 44 | 262 | 700 | 36 | 0 | white, `txt_maxl` = 60, start text `Running: -   Trials left: -` |
| `jProg` | Progress bar | 26 | 342 | 748 | 22 | | green, `val` = 0 |
| `hArm` | Hotspot | 24 | 388 | 240 | 68 | | |
| `hSw` | Hotspot | 280 | 388 | 240 | 68 | | |
| `hRst` | Hotspot | 536 | 388 | 240 | 68 | | |
| `hMem` | Hotspot | 440 | 12 | 140 | 32 | | |

**Events.** Select the object, then fill in the box at the bottom. Type the text exactly, with single spaces and no `0x`.

| Object | Touch Release Event | Everything else |
|---|---|---|
| `hArm` | `printh AA 01 FF FF FF` | leave empty |
| `hSw` | `printh AA 02 FF FF FF` | leave empty |
| `hRst` | `printh AA 03 FF FF FF` | leave empty |
| `hMem` | `page 1` | leave empty |

Leave the **Send Component ID** boxes unticked.

On the page itself (click an empty part of the page), set the **Preinitialize Event** to `printh AA 10 FF FF FF`.

### 3.3 Page 1 (memory)

Add a second page. Set its background to **image**, picture ID 1. Every Text object here uses **Crop image** with picture ID 1.

| Object | Type | x | y | w | h | Font | Notes |
|---|---|---|---|---|---|---|---|
| `tBoot` | Text | 440 | 78 | 320 | 32 | 0 | white, right aligned, `txt_maxl` = 30, start text `- / 32.0 KB` |
| `tSlA` | Text | 440 | 174 | 320 | 32 | 0 | same, start text `- / 128.0 KB` |
| `tSlB` | Text | 440 | 270 | 320 | 32 | 0 | same, start text `- / 128.0 KB` |
| `tRam` | Text | 440 | 366 | 320 | 32 | 0 | same, start text `- / 128.0 KB` |
| `jBoot` | Progress bar | 42 | 120 | 716 | 24 | | amber |
| `jSlA` | Progress bar | 42 | 216 | 716 | 24 | | green |
| `jSlB` | Progress bar | 42 | 312 | 716 | 24 | | green |
| `jRam` | Progress bar | 42 | 408 | 716 | 24 | | blue |
| `hBack` | Hotspot | 640 | 12 | 136 | 32 | | |

| Object | Touch Release Event |
|---|---|
| `hBack` | `page 0` |

Page 1 **Preinitialize Event**: `printh AA 11 FF FF FF`.

The start texts are only placeholders. The board writes the real totals from `flash_layout.h`, so the same screen file works for any board.

### 3.4 Program.s (important)

Open the **Program.s** tab and replace **everything** with the contents of [`nextion/Program.s`](nextion/Program.s):

```
bauds=115200
bkcmd=0
recmod=0
dim=100
page 0
```

Do not keep the default file. Its first lines are `baud=9600` and `printh 00 00 00 ff ff ff 88 ff ff ff`. They force the screen to 9600 baud at every power-up and send a power-on message at that speed, which looks like bursts of `00` bytes on the board's receive line.

| Line | What it does |
|---|---|
| `bauds=115200` | Sets the serial speed, and keeps it after power-off. Must be first. |
| `bkcmd=0` | The screen does not answer every command with a status code. |
| `recmod=0` | Normal command mode. |
| `dim=100` | Full backlight. |
| `page 0` | Start on the status page. |

### 3.5 Compile and put it on the screen

1. **Compile** (the toolbar button). There should be no errors.
2. **File, TFT file output**. Save the `.tft` to a folder you can find.
3. Copy the `.tft` to the **root** of a microSD card (**FAT32**, 32 GB or less). Only one `.tft` file on the card.
4. Power the screen **off**, insert the card, power **on**. The screen shows the update progress and then a success message.
5. Power **off**, remove the card, power **on** again.

## 4. What the two sides say to each other

All commands end with three `0xFF` bytes. The serial link is 115200 baud, 8 data bits, no parity, 1 stop bit.

### Screen to board

Every message is five bytes: `AA <code> FF FF FF`.

| Frame | Meaning | What the board does |
|---|---|---|
| `AA 01 FF FF FF` | ARM TRIAL pressed | Check the other slot, arm a trial, restart |
| `AA 02 FF FF FF` | SWITCH pressed | Check the other slot, make it confirmed, restart |
| `AA 03 FF FF FF` | RESET pressed | Restart |
| `AA 10 FF FF FF` | Page 0 opened | Redraw everything |
| `AA 11 FF FF FF` | Page 1 opened | Redraw everything |

The serial log prints every message it receives as one line, for example `[12345 ms] HMI rx: AA 01 FF FF FF`.

### Board to screen

Once a second (and at once when a page opens), the board sends the whole state. The objects are named with the page, so they update even while the other page is showing.

| Command | Example |
|---|---|
| `page0.tState.txt="..."` | `CONFIRMED A`, `TRIAL B`, `ARMED`, `SWITCHING`, `RESET` |
| `page0.tVerA.txt="..."` / `page0.tVerB.txt="..."` | `v13`, or `empty` if the slot header is not valid |
| `page0.tTrial.txt="..."` | `Running: A   Trials left: -` |
| `page0.jProg.val=N` | 0 to 100, progress of the 5-second healthy wait |
| `page1.tBoot.txt="..."`, `page1.tSlA.txt`, `page1.tSlB.txt`, `page1.tRam.txt` | `3.8 / 32.0 KB` |
| `page1.jBoot.val=N`, `jSlA`, `jSlB`, `jRam` | 0 to 100, percent used |

What the numbers mean:

- **Bootloader used:** the board scans the bootloader area backwards for the last programmed word.
- **Slot used:** 512 bytes of header plus the firmware size from the slot header.
- **RAM used:** static data and bss from the linker, so it does not include the stack.

### Speed handling

With the `Program.s` above the screen is already at 115200 when the board starts. As a safety net the board also sends `baud=115200` at 9600 once at start-up. A screen already at 115200 ignores it. If the board later sees a burst of six or more `00` bytes on its receive line, it assumes the screen restarted at 9600, logs `HMI: screen restarted? (count N)`, and sends the speed setting again (at most once every 3 seconds).

## 5. Troubleshooting

| What you see | Likely cause |
|---|---|
| Screen shows the background but no text | The screen file is fine but the board is not talking to it. Check PC6 goes to the screen's RX, and the screen is at 115200 (`Program.s`). |
| Log shows only `HMI rx: 00 00 00 00 ...` | The screen is sending at 9600, usually the default `Program.s`. Replace it as in 3.4. |
| Text on the screen does not change, only some objects update | A wrong object name. A command for an unknown object is ignored silently (`bkcmd=0`), so compare every name with 3.2 and 3.3 letter by letter, including capitals. |
| Log shows `HMI: screen restarted? (count N)` again and again | The screen is resetting: weak 5 V supply, thin cable, or ground not shared. |
| Taps give no `AA 0x` frame | The Touch Release Event is empty, typed in the Touch Press box, or has a typo. |
| Text shows but never changes | A wrong object name, or the board is restarting. Watch the log. |
| `.tft` upload fails | The card is not FAT32 or has more than one `.tft` file. |
| Screen is dim | `dim=` in `Program.s` is lower than 100. |

A useful test that needs no touching: in the Nextion Editor, open **Debug**, choose the serial port of a USB-serial adapter wired to the screen (adapter TX to screen RX, adapter RX to screen TX, grounds joined) at 115200, and tap each button. The returned-data box should show the `AA 01`, `AA 02` and `AA 03` frames.

## 6. How it is built in the code

| File | Role |
|---|---|
| `core/app/app_hmi.c` / `.h` | Builds the commands, parses the frames, runs the buttons. No chip-specific code. Compiled only when `APP_HMI_ENABLE` is defined (the Nucleo makefile does this), so projects that link the whole `core/app` folder, like the Blue Pill's, are not affected. |
| `core/common/port.h` | Declares the screen functions the port must provide: `port_hmi_init`, `port_hmi_putc`, `port_hmi_getc`, `port_hmi_set_baud`, and also `port_reset`, `port_ram_used_bytes`, `port_ram_total_bytes`. |
| `boards/f446_nucleo/port/port_f446.c` | USART6 on PC6 and PC7. Received bytes are caught by an interrupt and kept in a 128-byte buffer, so none are lost while the app is busy. |
| `core/app/app_boot.c` | `app_delay()` checks every 10 ms, feeds the watchdog and calls a registered function. The Nucleo registers `hmi_task`, so the screen is read often even during long waits. |

To port the screen to another board, implement the five `port_hmi_*` and reset functions and add `-DAPP_HMI_ENABLE` to that board's app build.
