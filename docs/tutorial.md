# Tutorial: your first A/B update, from zero (Nucleo-F446RE)

This tutorial takes you from an empty desk to a board that **updates itself, tries the new firmware, and goes back to the old one when the new one is bad**. Nothing here assumes you have seen a bootloader before. Every step says what to do and **why**.

Time needed: about 45 minutes. Only the first part needs patience, the rest is quick.

**You need:** a NUCLEO-F446RE and a USB cable (the one that came with it, or any cable that carries data), a Windows, Linux or Mac computer, and Python 3. The touch screen is optional (Part 8).

---

## Part 0: The idea in one minute

A normal microcontroller holds **one** program. If an update goes wrong halfway, the board is dead until someone reconnects a programmer.

This project keeps **two copies** of your program:

```
  flash memory
  +-------------------+  0x08000000
  | bootloader (32 KB)|  small program that starts first, decides which slot to run
  +-------------------+  0x08008000
  | boot info (2x16KB)|  a "notebook": which slot is the good one, how many tries are left
  +-------------------+  0x08020000
  | slot A (128 KB)   |  one copy of your firmware
  +-------------------+  0x08040000
  | slot B (128 KB)   |  the other copy
  +-------------------+  0x08080000  (end of flash)
```

When the board starts, the **bootloader** runs first. It reads the notebook, **checks** the chosen slot (is the header right, is the checksum right), and only then jumps into it. A new update goes into the slot that is **not** running and is put **on trial**: it gets 3 tries. If it proves itself healthy (runs for about 5 seconds), it becomes the confirmed slot. If it crashes, hangs, or never confirms, the tries run out and the bootloader goes **back to the old slot**. A hardware watchdog catches hangs.

That is the whole project. The rest of this tutorial lets you watch each part happen.

---

## Part 1: Install the tools

You need three things.

**1. A serial terminal** to read the board's messages. Any one of: PuTTY, Tera Term, the Arduino IDE's Serial Monitor, or `minicom` on Linux. *Why:* the bootloader prints what it is doing, and that is how you know it works.

**2. Python 3** (check with `python --version`). *Why:* the image tool `make_image.py` adds the header and checksum to your firmware.

**3. The ARM compiler and make** (only to build yourself):

- Windows: install the *Arm GNU Toolchain* (`arm-none-eabi`) from Arm's site, tick "Add to PATH", and install `make` (for example through MSYS2 or Chocolatey: `choco install make`).
- Linux: `sudo apt install gcc-arm-none-eabi make`
- Mac: `brew install --cask gcc-arm-embedded` and `brew install make`

Check: open a new terminal and run `arm-none-eabi-gcc --version` and `make --version`. Both must print a version.

Optional: **STM32CubeProgrammer** (from ST), needed in Part 5 to flash a single slot.

---

## Part 2: Get the code and build

```
git clone https://github.com/Al-ghazali251/stm32-ab-bootloader
cd stm32-ab-bootloader/boards/f446_nucleo
make -f f446.mk
```

*What this does:* it compiles three programs into the `build` folder: the **bootloader**, and your **application twice** (once linked to run from slot A's address, once for slot B's). The application must be built per slot because code has fixed addresses inside it, so a copy built for A cannot run from B.

Now wrap each application in a header:

```
python make_image.py --slot A --version 1 build/app_slot_a.bin
python make_image.py --slot B --version 1 build/app_slot_b.bin
```

*What this does:* it puts a 512-byte header in front of the firmware. The header holds a magic number, the size, the address it was built for, a version, and CRC-32 checksums. The bootloader will refuse any image whose header or checksum does not match. The output files are `build/slot_a_v1.bin` and `build/slot_b_v1.bin`.

Finally glue bootloader and both slots into **one** file:

```
python make_factory.py build/bootloader.bin build/slot_a_v1.bin build/slot_b_v1.bin
```

*Why one file:* the board's USB drive only accepts a file that starts at the very beginning of flash. `factory.bin` is exactly that: bootloader, then slot A, then slot B, with empty space (0xFF) between.

---

## Part 3: Flash the board

1. Plug the Nucleo into the computer. A drive named **NODE_F446RE** appears.
2. Drag `build/factory.bin` onto that drive.
3. The red/green LED on the ST-LINK part blinks for a second or two, then stops. Done.

If nothing happens: try another USB cable (many are charge-only).

---

## Part 4: Watch it boot

1. Find the board's serial port. Windows: Device Manager, "STMicroelectronics STLink Virtual COM Port". Linux: `/dev/ttyACM0`.
2. Open it at **115200 baud**, 8 data bits, no parity, 1 stop bit.
3. Press the **black RESET** button on the board.

You should see:

```
BL: start (Nucleo-F446RE)
BL: reset cause: ...
BL: boot info found
BL: seq=1 slot=A CONFIRMED trials=0
BL: verify slot A -> 0
BL: jump to slot A
APP: slot A running, notebook says slot A CONFIRMED trials=0
APP: watchdog started (about 4 s)
```

How to read it:

| Line | Meaning |
|---|---|
| `BL:` | printed by the bootloader. `APP:` is the application. |
| `seq=1` | the notebook's page number. It goes up every time something is saved. |
| `slot=A CONFIRMED` | A is the trusted slot. |
| `verify slot A -> 0` | the six checks passed. 0 means good; 1 to 6 name the check that failed. |
| `jump to slot A` | the bootloader hands over to the application. |

The green LED **LD2** blinks slowly while slot A runs. (In slot B it double-flashes, so you can tell them apart without a computer.)

*Reset again.* `seq` does **not** change: a normal boot writes nothing, so flash wear stays minimal.

---

## Part 5: Make a new version and update

Pretend you fixed a bug. Open `boards/f446_nucleo/app/main.c` and find the loop that blinks LD2. Change the blink speed, or anything you will notice. **Keep** these things:

- the calls `board_init()`, `log_init()`, `app_boot_init()` before the loop and `app_boot_task()` inside it. They are how the application tells the bootloader "I am healthy".
- `app_delay()` instead of a plain delay. It feeds the watchdog. A loop that blocks for more than 4 seconds without feeding it will be reset, which the bootloader treats as a failed trial.

Rebuild and make a **version 2** image for the slot that is **not running**. You are in slot A, so update B:

```
make -f f446.mk
python make_image.py --slot B --version 2 build/app_slot_b.bin
```

Flash it with STM32CubeProgrammer:

1. Connect (ST-LINK, SWD).
2. Open **Erasing & Programming**.
3. Pick `build/slot_b_v2.bin`, set the **Start address to `0x08040000`**. (Check this box every time. It may keep an old address.)
4. Tick "Verify programming", press **Start Programming**.

*Why only B:* A is running and trusted. Never overwrite the slot you are running from.

Nothing changes yet. The bootloader still runs A. B just holds a new, unproven version.

---

## Part 6: Arm the trial

Pretend "a new image has arrived". On the real product, an update tool would do this. Here you do it by hand:

1. **Hold** the blue **B1** button.
2. While holding it, tap the black **RESET** button.
3. Keep B1 down through the bootloader's **3 quick LD2 blinks**, then let go. (Hold longer and the next reset arms it again.)

You should see:

```
BL: B1 held, arming TRIAL on slot B with 3 trials
BL: seq=2 slot=B TRIAL trials=3
BL: trial attempt, left after this one: 2
BL: verify slot B -> 0
BL: jump to slot B
APP: slot B running, notebook says slot B TRIAL trials=2
APP: watchdog started (about 4 s)
APP: slot B confirmed
```

What happened, in order:

1. The bootloader flipped the notebook to "slot B, on TRIAL, 3 tries".
2. It crossed off **one try before jumping**. This matters: if the new image crashes instantly, the try is already counted and the board cannot loop forever.
3. It verified B and jumped.
4. B ran for about 5 seconds, so the application called itself healthy and **confirmed**. The notebook now says `slot=B CONFIRMED`.

Reset once more: `slot=B CONFIRMED trials=0`. B is the main slot now.

---

## Part 7: Break it on purpose (the interesting part)

A bootloader proves itself when things go wrong. Try each.

### 7a. A new image that crashes: the tries run out

1. Arm a trial again (Part 6). The board goes to the other slot.
2. Press **RESET within 3 seconds**, so the application never gets to confirm. Do it three more times.

Watch `trials` fall `3, 2, 1, 0`, and then:

```
BL: seq=N slot=A TRIAL trials=0
BL: trials used up, rollback to slot B
BL: verify slot B -> 0
BL: jump to slot B
```

You are back on the old, trusted slot. No programmer was needed.

### 7b. A damaged image is refused

Make damaged test files and flash one into the idle slot:

```
python make_test_images.py
```

This creates `slot_x_bad_firmware.bin`, `slot_x_bad_version.bin` and `slot_x_bad_header.bin` (and `slot_y_...` for the other slot) in `build/`. Flash `slot_y_bad_firmware.bin` into the idle slot (`0x08020000` for A, `0x08040000` for B), then arm a trial. Expected:

```
BL: verify slot A -> 6
BL: slot A bad, trying slot B
BL: verify slot B -> 0
BL: saved: slot B CONFIRMED
BL: jump to slot B
```

Code 6 means "the checksum of the firmware does not match". The bootloader caught the bad image **before running it** and fell back at once.

The codes: 1 no magic number (slot empty), 2 unknown header version, 3 header checksum wrong, 4 built for the other slot's address, 5 bad size, 6 firmware checksum wrong.

### 7c. Both slots bad

Flash a bad image into **both** slots and reset. The bootloader prints `no bootable slot, error 6`, and **LD2 blinks 6 times, pauses, repeats** (slow blinks, so you can tell it from the 3 quick boot blinks). A programmer is needed to recover: drag `factory.bin` onto the drive again.

### 7d. A hanging image (needs a special build)

Set `SIMULATE_HANG` to 1 in `core/app/app_boot.c`, build and flash that image as the idle slot, set it back to 0, then arm a trial. The application hangs on purpose, the watchdog resets the board after about 4 seconds (`reset cause: WATCHDOG`), and after three of those the bootloader rolls back.

The full list of checks, with the expected log lines, is in [`regression-f446.md`](regression-f446.md).

---

## Part 8: Add the touch screen (optional)

With a Nextion screen you can see both slots' versions and the memory use, and press **ARM TRIAL**, **SWITCH** and **RESET** instead of using B1. Follow [`nextion-screen.md`](nextion-screen.md).

---

## Part 9: Use it for your own firmware

1. Write your code in `boards/f446_nucleo/app/main.c` (keep the lines listed in Part 5).
2. Add extra `.c` files to `APP_SRC` in `f446.mk`.
3. Your program may use up to **127.5 KB** per slot (the first 512 bytes of the slot are the header).
4. For every release: build, make the image for the **idle** slot with a **higher version number**, flash it at that slot's address, arm the trial.

---

## Troubleshooting

| Problem | Likely cause |
|---|---|
| No `NODE_F446RE` drive | Charge-only USB cable, or the board is not powered. |
| Nothing in the terminal | Wrong COM port, or the baud rate is not 115200. |
| Log shows `verify slot A -> 1` | Slot A is empty: you flashed a single file at the wrong address, or without the "start address" box set. |
| `-> 4` | The image was built for the other slot. Build with the right `--slot`. |
| Trial never confirms | The application blocks for more than about 5 seconds in a row, or never calls `app_boot_task()`. |
| Board resets every 4 seconds | The watchdog is not being fed. Use `app_delay()`. |
| Dragged file is ignored | It must be the whole `factory.bin`. A single slot file does not start at `0x08000000`. |

## What to read next

- [`../README.md`](../README.md): flash map, slot header layout and the boot decision flowchart.
- [`regression-f446.md`](regression-f446.md): the full test checklist.
- Porting to another chip: the "Porting to another chip" section of the README.
