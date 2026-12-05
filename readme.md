# stm32-ab-bootloader

**A/B firmware slots with verification, trial boots, automatic rollback and a hardware watchdog, on a 64 KB STM32F103.**

A bad update should never leave a device dead. This project is a small bootloader plus a matching application for an STM32F103C8 (the "Blue Pill") that keeps **two firmware slots**, checks them before running, tries a new image on probation, and **takes it back by itself** if it fails or hangs. An STM32F446 (Nucleo) port is planned.

<!-- Add the demo GIF or video here, for example: ![rollback demo](docs/rollback-demo.gif) -->

> **Status:** the bootloader logic is working and tested on hardware. Images are currently loaded with an ST-LINK; receiving updates over a serial link is the next piece (see the [roadmap](#roadmap)).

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
  O -- bad --> E[Error code on PA4]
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

## Tested behaviour

Every row below was run on hardware and checked on the serial log or the blink codes.

| Situation | Result |
|---|---|
| Empty slot | Refused (code 1) |
| Unknown header version / damaged header / image for the other slot / damaged firmware | Refused (codes 2, 3, 4, 6) |
| Active slot damaged, other slot good | Switches in the same boot and saves the switch, in both directions |
| Both slots damaged | No jump, error code on PA4 |
| New image on trial that confirms itself | Keeps its slot, no more counting |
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

<!-- Fill these in from the Build Analyzer before publishing, or delete this section. -->

| Item | Used |
|---|---|
| Bootloader flash (serial log on) | _X.XX_ KB of 16 KB |
| Bootloader flash (serial log off) | _X.XX_ KB of 16 KB |
| Application per slot | _X.XX_ KB of 22.5 KB |

## Hardware and tools

- STM32F103C8T6 board ("Blue Pill") and an ST-LINK V2
- A 3.3 V USB-serial adapter (adapter RX to PA9, GND to GND) for the log
- A jumper wire for PA8, used as the test switch
- STM32CubeIDE and STM32CubeProgrammer
- Python 3

> If your board is a clone, tie BOOT0 and BOOT1 to GND. On the clone used here they floated and caused random resets.

## Build and run

1. Open the two projects in STM32CubeIDE: `bootloader/` and `app/`.
2. Build the bootloader, then the app in both configurations (**SLOT A** and **SLOT B**).
3. From the `app/` folder, make the slot images:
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

## Repository layout

```
bootloader/    STM32CubeIDE project: the bootloader (bl_boot, bl_slot, bl_bootinfo, bl_jump, bl_log)
app/           STM32CubeIDE project: the application, built twice (SLOT A / SLOT B)
               make_image.py, make_test_images.py, calcCRC.py
```

## Limitations

- **Images are loaded with the ST-LINK.** There is no update over a wire yet, so this is not an over-the-air updater.
- **PA8 is a test harness** that stands in for "a new image arrived in the other slot".
- **CRC-32 protects against accidents, not attackers.** There are no signatures yet.
- The bootloader itself is not updatable in the field and is not write-protected.
- If both slots are bad, a programmer is needed.
- The bootloader does not run under the watchdog.
- Flash erase and write stall the CPU on this single-bank chip.

## Roadmap

- [x] A/B slots with headers and six-step verification
- [x] Boot info notebook, trial boots, failover and rollback
- [x] Confirm-after-healthy-running and hardware watchdog
- [ ] Receive an image over UART and write it to the idle slot
- [ ] Live status dashboard
- [ ] Power-cut and fault-injection tests
- [ ] STM32F446 (Nucleo) port, sharing one core
- [ ] Signed images
- [ ] Update over GSM, then CAN

## Acknowledgements

The first steps (jumping to an application, a magic number, a CRC check, an OTA flag) were learned from the ControllersTech *STM32 Custom Bootloader* tutorial series. The A/B slot design, the headers, the boot info notebook, the trial and rollback logic, the watchdog and the tooling are my own work on top of it.

## License

MIT, see [LICENSE](LICENSE). The `Drivers/` folders contain ST's HAL and CMSIS libraries under their own licenses.