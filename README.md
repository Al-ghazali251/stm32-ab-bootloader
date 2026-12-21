# stm32-ab-bootloader

**A/B firmware slots with verification, trial boots, automatic rollback and a hardware watchdog, on a 64 KB STM32F103.**

A bad update should never leave a device dead. This project is a small bootloader plus a matching application for an STM32F103C8 (the "Blue Pill") that keeps **two firmware slots**, checks them before running, tries a new image on probation, and **takes it back by itself** if it fails or hangs.

The decision logic lives in a chip-independent `core/` folder. All hardware access goes through a small "port" interface, so another chip needs a new port, not a new bootloader. An STM32F446 (Nucleo-F446RE) port is included. It boots, runs both slots, arms trials from the **B1** button or from an optional **Nextion touch screen**, and shows the state of both slots and the memory use ([screen guide](docs/nextion-screen.md)). Its full test checklist is still to be run on hardware.

> **Status:** the bootloader logic is working and has been fully tested on hardware on the Blue Pill (see [Testing](#testing)). The Nucleo-F446RE port runs on hardware; its checklist is in [`docs/regression-f446.md`](docs/regression-f446.md). Images are currently loaded with an ST-LINK; receiving updates over a serial link is the next piece (see the [roadmap](#roadmap)).

> **New here?** Read [how it is built, from first principles](docs/design-from-first-principles.md) to understand the ideas, then follow the hands-on [tutorial](docs/tutorial.md): build, flash, update, trial, rollback, in about 45 minutes.

## What it does

- **Two slots (A and B)**, each with its own header: size, CRC-32, firmware version, and the address the firmware was built for.
- **Six-step verification** before every jump, cheapest check first, each failure with its own code.
- **Automatic failover:** if the chosen slot is bad, the bootloader tries the other one in the same boot and remembers the switch.
- **Boot info notebook:** the active slot, its state (confirmed or on trial) and the trials left, stored in two alternating flash pages with sequence numbers and CRCs, so a power cut never leaves it unreadable.
- **Trial boots:** a new image gets 3 attempts. One attempt is crossed off *before* each jump, so a crash loop always ends.
- **The app confirms itself** after 5 seconds of healthy running, and the image keeps its slot.
- **Hardware watchdog (IWDG):** a hung image is reset by the chip, uses up its trials, and is rolled back.
- **Serial log** from both the bootloader and the app on the same wire (115200 baud).

## How it works

### Flash map (64 KB)

| Region | Address | Size |
|---|---|---|
| Bootloader | `0x08000000` | 16 KB |
| Boot info, page 0 | `0x08004000` | 1 KB |
| Boot info, page 1 | `0x08004400` | 1 KB |
| Slot A (512 B header + firmware at `0x08004A00`) | `0x08004800` | 23 KB |
| Slot B (512 B header + firmware at `0x0800A600`) | `0x0800A400` | 23 KB |

The same application source is built twice, each time linked for its own slot's address (two linker scripts and two build configurations), because machine code contains absolute addresses and cannot move between slots.

### Slot header (first 512 bytes of each slot, created by `make_image.py`)

| Offset | Field |
|---|---|
| `+0x00` | magic `0x41423031` ("AB01") |
| `+0x04` | header version |
| `+0x08` | link address (where the firmware was built to run) |
| `+0x0C` | firmware size in bytes |
| `+0x10` | firmware CRC-32 |
| `+0x14` | firmware version |
| `+0x18` | header CRC-32 (covers the six words above) |
| `+0x1C...` | reserved, `0xFF` |

The verification codes are: **1** no magic, **2** unknown header version, **3** header CRC mismatch, **4** firmware built for the other slot, **5** bad size, **6** firmware CRC mismatch. (**7** means a verified slot's jump returned, which should not happen.)

### Boot decision

```mermaid
flowchart LR
  R[Reset] --> B[Bootloader starts]
  B --> N[Read boot info]
  N --> T{On trial?}
  T -- trials left --> C[Cross off one trial, save]
  T -- none left --> RB[Roll back to other slot, save]
  T -- no --> V
  C --> V{Verify chosen slot}
  RB --> V
  V -- good --> J[Jump to the slot]
  V -- bad --> O{Verify other slot}
  O -- good --> S[Save the switch, jump]
  O -- bad --> E["Error code on the LED (PA4 on Blue Pill, LD2 on Nucleo)"]
```

### Life of an update

```mermaid
stateDiagram-v2
  [*] --> ConfirmedA
  ConfirmedA --> TrialB: update arrives, 3 trials
  TrialB --> ConfirmedB: app confirms after 5 s
  TrialB --> ConfirmedA: trials used up, rollback
```

A broken image either fails verification (skipped at once), crashes or resets early (uses up its trials), or hangs (the watchdog resets it, using up its trials). All three end with the last confirmed image running again.

## Testing

[`docs/regression-f103.md`](docs/regression-f103.md) lists every test with the serial log lines to expect. Every row below was run on the **Blue Pill (STM32F103)** and checked on the serial log or the blink codes. The same checklist for the Nucleo-F446RE is in [`docs/regression-f446.md`](docs/regression-f446.md); its results table is still empty.

| Situation | Result |
|---|---|
| Empty slot | Refused (code 1) |
| Unknown header version / damaged header / image for the other slot / damaged firmware | Refused (codes 2, 3, 4, 6) |
| Active slot damaged, other slot good | Switches in the same boot and saves the switch, in both directions |
| Both slots damaged | No jump, error code blinked on the LED (PA4 on the Blue Pill) |
| Update arrives corrupt and is put on trial | Refused at once, back to the confirmed slot |
| New image on trial that confirms itself | Keeps its slot, no more counting |
| New image on trial that crashes early | Trials run out, then rollback |
| New image on trial that hangs | Watchdog resets it 3 times, then rollback |

Rollback of a hanging image, taken from the serial log:

```
BL: start
BL: reset cause: WATCHDOG pin
BL: boot info found
BL: seq=125 slot=A TRIAL trials=0
BL: trials used up, rollback to slot B
BL: verify slot B -> 0
BL: jump to slot B
APP: slot B running, notebook says slot B CONFIRMED trials=0
```

## Resource use

Sizes are the flash used by the program, read from the build (STM32CubeIDE Build Analyzer for the Blue Pill, the linker's memory report for the Nucleo).

**Blue Pill (STM32F103, 64 KB flash)**

| Item | Used |
|---|---|
| Bootloader flash (serial log on) | 6.75 KB of 16 KB (Debug build) |
| Bootloader flash (serial log off) | 5.21 KB of 16 KB (Debug build) |
| Application per slot | 8.71 KB of 22.5 KB (Debug build of the demo application) |
| RAM, application | 1.65 KB of 20 KB |

**Nucleo-F446RE (STM32F446, 512 KB flash)**, built with `arm-none-eabi-gcc` 13.2.1, `-Os`

| Item | Used |
|---|---|
| Bootloader flash (serial log on) | 3.84 KB of 32 KB |
| Bootloader flash (serial log off) | 2.64 KB of 32 KB |
| Application per slot, with the touch-screen code | 6.0 KB of 127.5 KB |
| RAM, application (data + bss) | about 1.7 KB of 128 KB |

## Hardware and tools

**Blue Pill version**

- STM32F103C8T6 board ("Blue Pill") and an ST-LINK V2
- A 3.3 V USB-serial adapter (adapter RX to PA9, GND to GND) for the log
- A jumper wire for PA8, used as the test switch
- STM32CubeIDE and STM32CubeProgrammer
- Python 3

**Nucleo-F446RE version**

- A NUCLEO-F446RE board and a USB cable (the ST-LINK on the board is the programmer and the serial log)
- Optional: a Nextion 7" Intelligent touch screen (`NX8048P070`) with a separate 5 V supply, see [`docs/nextion-screen.md`](docs/nextion-screen.md)
- To flash only: nothing else. To build: `arm-none-eabi-gcc`, `make` and Python 3. STM32CubeProgrammer is needed to flash a single slot image.

> If your board is a clone, tie BOOT0 and BOOT1 to GND. On the clone used here they floated and caused random resets.

## Build and run (Blue Pill)

1. In STM32CubeIDE choose **File, Import, General, Existing Projects into Workspace**. Select the folder `boards/f103_bluepill`, tick both projects (`F103_bootloader` and `F_103 Application`) and **untick "Copy projects into workspace"**. The projects link to `core/` and to the board's `port/` folder with relative paths, so nothing else needs configuring.
2. Build `F103_bootloader` (configuration **Debug**), then `F_103 Application` in both configurations, **SLOT A** and **SLOT B**.
3. From the `boards/f103_bluepill/app` folder, make the slot images:
   ```
   python make_image.py --slot A --version 1 "SLOT A/application.bin"
   python make_image.py --slot B --version 1 "SLOT B/application.bin"
   ```
4. Flash with STM32CubeProgrammer: the bootloader ELF, then `slot_a_v1.bin` at `0x08004800` and `slot_b_v1.bin` at `0x0800A400`. Check the start address box on every `.bin`, since it can default to the bootloader's address.
5. Open a serial terminal at 115200 and reset the board.

**Try the rollback:** to pretend an update has arrived, hold PA8 to GND through the bootloader's three quick LED blinks. The other slot is put on trial.

**Make damaged images for testing:**
```
python make_test_images.py
```

**Put your own firmware on the Blue Pill:**
1. Your code goes into the `F_103 Application` project (`boards/f103_bluepill/app`), in the main loop of `main.c`. Keep the lines that start the boot helper (`app_boot_init()` once, `app_boot_task()` in the loop) and use `app_delay()` instead of a plain delay, because it feeds the watchdog. Do not block for more than about 4 seconds without feeding it.
2. Build the project in both configurations, **SLOT A** and **SLOT B**. The two builds differ only in the address they are linked at.
3. Make the image for the **inactive** slot with a version number higher than before, for example `python make_image.py --slot B --version 2 "SLOT B/application.bin"`.
4. Flash that `.bin` at its slot address (`0x08004800` for A, `0x0800A400` for B) with STM32CubeProgrammer, then arm the trial with PA8 as described above.

## Nucleo-F446RE: build, flash and arm a trial

This board needs no extra hardware: the log goes out on the ST-LINK USB virtual COM port (USART2), **LD2** is the LED and the blue **B1** button is the test switch.

**Flash map (512 KB):** bootloader in sectors 0 and 1 (32 KB at `0x08000000`), boot info in sectors 2 and 3 (16 KB each), slot A at `0x08020000` (128 KB), slot B at `0x08040000` (128 KB).

**Build** (needs `arm-none-eabi-gcc`, `make` and Python 3), from `boards/f446_nucleo`:
```
make -f f446.mk
python make_image.py --slot A --version 1 build/app_slot_a.bin
python make_image.py --slot B --version 1 build/app_slot_b.bin
python make_factory.py build/bootloader.bin build/slot_a_v1.bin build/slot_b_v1.bin
```

**Flash everything at once:** plug in the Nucleo and drag `build/factory.bin` onto the `NODE_F446RE` drive. It holds the bootloader and both slots. To flash a single image at a slot address, use STM32CubeProgrammer with start address `0x08020000` (A) or `0x08040000` (B). The drag-and-drop drive only accepts a file that starts at `0x08000000`.

**Watch the log:** open the ST-LINK COM port at 115200 baud and press the black RESET button. LD2 blinks slowly in slot A and double-flashes in slot B.

**Arm a trial** (pretend a new image arrived in the other slot):
1. Press and hold **B1**.
2. While holding it, tap **RESET**.
3. Keep holding B1 through the bootloader's 3 quick LD2 blinks, then let go. If you hold it longer, the next reset arms it again.

The other slot goes on trial with 3 attempts. If its app stays healthy for about 5 seconds it confirms itself, otherwise the trials run out and the board returns to the old slot. The expected log lines are in `docs/regression-f446.md`.

### Touch screen

A Nextion screen adds a status page (versions, running slot, trials left) and a memory page, plus **ARM TRIAL**, **SWITCH** and **RESET** buttons. Wiring, the screen project, `Program.s` and the message format are in [`docs/nextion-screen.md`](docs/nextion-screen.md). The screen is optional: without it, the log and B1 work as before.

### Your own firmware (Nucleo)

**Ship a new version of your firmware:**
1. Put your code in `boards/f446_nucleo/app/main.c`, inside the `while (1)` loop. Keep `board_init()`, `log_init()`, `app_boot_init()` and the `app_boot_task()` call in the loop, and use `app_delay()` instead of a plain delay (it feeds the watchdog). Never block for more than about 4 seconds without calling `port_wdt_feed()`. Add any extra `.c` files to `APP_SRC` in `f446.mk`.
2. Build, then make the image for the **inactive** slot with a new version number, for example `python make_image.py --slot B --version 2 build/app_slot_b.bin`.
3. Flash that `.bin` at its slot address with STM32CubeProgrammer.
4. Arm the trial with B1.

## Repository layout

```
core/
  common/    rules used by both programs: boot info records, CRC, logger, port.h
  boot/      the bootloader's rules: boot decision, slot verification, jump
  app/       the application's rules: confirm after healthy running, watchdog feeding
boards/
  f103_bluepill/
    bootloader/   STM32CubeIDE project (main.c, pins, linker script)
    app/          STM32CubeIDE project built twice (SLOT A / SLOT B), plus the image tools
    port/         flash_layout.h and port_f103.c: everything specific to this chip
  f446_nucleo/
    bootloader/   main.c and linker script (32 KB region)
    app/          main.c (your firmware goes here) and one linker script per slot
    port/         flash_layout.h, port_f446.c (register level, no HAL), board_f446.h
    startup/      ST startup file and system_stm32f4xx.c
    Drivers/      ST and ARM CMSIS register headers (with their licenses)
    f446.mk       build file: make -f f446.mk
    make_image.py, make_test_images.py, make_factory.py   image tools
docs/
  regression-f103.md, regression-f446.md   test checklists
  design-from-first-principles.md          the ideas, built up from the problem
  tutorial.md                              step-by-step walkthrough (Nucleo)
  nextion-screen.md                        wiring, screen project and protocol
  nextion/                                 Program.s and the screen's background pictures (with the script that draws them)
  logs/                                    saved serial logs
```

## Porting to another chip

The code in `core/` never touches a register. It needs these from the port (`core/common/port.h`):

| Need | Function |
|---|---|
| Erase and write flash | `port_flash_erase`, `port_flash_write` |
| Serial log output | `port_log_init`, `port_log_putc`, `port_log_flush` |
| Starting an application | `port_ram_contains`, `port_start_app` |
| Time | `port_tick_ms`, `port_delay_ms` |
| Hardware watchdog | `port_wdt_start`, `port_wdt_feed` |

A new board adds a folder under `boards/` with its own `port_<chip>.c`, `flash_layout.h` (the addresses of its slots and boot info pages) and two linker scripts. The STM32F446 port in `boards/f446_nucleo` is a worked example.

## Limitations

- **Images are loaded with the ST-LINK.** There is no update over a wire yet, so this is not an over-the-air updater.
- **PA8 (Blue Pill) and B1 (Nucleo) are test harnesses** that stand in for "a new image arrived in the other slot". On the Nucleo, the touch screen's ARM TRIAL button does the same job.
- **A confirmed image that later starts hanging** is reset by the watchdog, but the bootloader keeps booting it. A fallback to the other slot after repeated watchdog resets is planned.
- **CRC-32 protects against accidents, not attackers.** There are no signatures yet.
- The bootloader itself is not updatable in the field and is not write-protected.
- If both slots are bad, a programmer is needed.
- The bootloader does not run under the watchdog.
- Flash erase and write stall the CPU on this single-bank chip.

## Roadmap

- [x] A/B slots with headers and six-step verification
- [x] Boot info notebook, trial boots, failover and rollback
- [x] Confirm-after-healthy-running and hardware watchdog
- [x] Chip-independent core with a port layer
- [ ] Fall back to the other slot after repeated watchdog resets
- [ ] Receive an image over UART and write it to the idle slot
- [x] STM32F446 (Nucleo) port, sharing the same core (runs on hardware; regression run pending)
- [x] Live status screen with arm, switch and reset buttons (Nextion, Nucleo)
- [ ] Run the full regression checklist on the Nucleo
- [ ] Power-cut and fault-injection tests
- [ ] Signed images
- [ ] Update over GSM, then CAN

## Acknowledgements

The first steps (jumping to an application, a magic number, a CRC check, an OTA flag) were learned from the ControllersTech *STM32 Custom Bootloader* tutorial series. The A/B slot design, the headers, the boot info notebook, the trial and rollback logic, the watchdog, the port layer and the tooling are my own work on top of it.

## License

MIT, see [LICENSE](LICENSE). The `Drivers/` folders contain ST's HAL and CMSIS libraries under their own licenses.