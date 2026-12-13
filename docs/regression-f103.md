# Regression checklist: Blue Pill (STM32F103)

Run this after every restructuring step. Compare the **lines**, not the `seq` numbers (they change on every run).

## Setup

- Both slots hold good images (made with `make_image.py`), flashed at `0x08004800` (slot A) and `0x0800A400` (slot B).
- Serial terminal at 115200 baud (adapter RX on PA9). PA8 is the test wire.
- Damaged test images made with `python make_test_images.py` (in the `app` folder).
- Start with a plain reset and the notebook CONFIRMED on either slot. X is the active slot, Y the other one.

## Tests

### T0: Normal boot

Plain reset. Pass when:

```
BL: start
BL: reset cause: ...
BL: boot info found
BL: seq=N slot=X CONFIRMED trials=0
BL: verify slot X -> 0
BL: jump to slot X
APP: slot X running, notebook says slot X CONFIRMED trials=0
APP: watchdog started (about 4 s)
```

Reset again: `seq` is unchanged (a normal boot writes nothing).

### T1: Damaged active slot, failover

Flash `slot_x_bad_firmware.bin` into the active slot X. Plain reset. Pass when:

```
BL: verify slot X -> 6
BL: slot X bad, trying slot Y
BL: verify slot Y -> 0
BL: saved: slot Y CONFIRMED
BL: jump to slot Y
```

Reset again: the log says `slot=Y CONFIRMED` and slot X is not mentioned. Reflash a good image into slot X: the board still stays on Y.

### T2: Other kinds of damage

Repeat T1 with each file. Pass when the verify line shows the code, followed by the same failover lines:

| File | Code |
|---|---|
| `slot_x_bad_version.bin` | `-> 2` |
| `slot_x_bad_header.bin` | `-> 3` |
| An image of the other slot flashed at X's address | `-> 4` |
| Slot X erased (nothing flashed) | `-> 1` |
| `slot_x_bad_firmware.bin` | `-> 6` |

### T3: Both slots damaged

Flash the bad firmware image into both slots. Plain reset. Pass when:

```
BL: verify slot X -> 6
BL: slot X bad, trying slot Y
BL: verify slot Y -> 6
BL: no bootable slot, error 6
```

PA4 blinks 6 times, a pause, and repeats. Then restore both good images.

### T4: A good update on trial confirms itself

Hold PA8 to GND through the bootloader's quick blinks, then let go. Wait about 8 seconds. Pass when:

```
BL: PA8 held, arming TRIAL on slot Y with 3 trials
BL: seq=N slot=Y TRIAL trials=3
BL: trial attempt, left after this one: 2
BL: verify slot Y -> 0
BL: jump to slot Y
APP: slot Y running, notebook says slot Y TRIAL trials=2
APP: watchdog started (about 4 s)
APP: slot Y confirmed
```

Plain reset: `slot=Y CONFIRMED trials=0`, with no trial lines.

### T5: The trial counter runs out

Arm a trial with PA8 as in T4, then press reset **within 3 seconds**, three more times, so the app never confirms. Pass when `trials` falls `3`, `2`, `1`, `0` over the four boots, and the fourth shows:

```
BL: seq=N slot=Y TRIAL trials=0
BL: trials used up, rollback to slot X
BL: verify slot X -> 0
BL: jump to slot X
```

### T6: A hanging image is rolled back by the watchdog

Build the **non-active** slot with `SIMULATE_HANG` set to 1 in `app_boot.c`, make the image, flash it, then set `SIMULATE_HANG` back to 0. Arm a trial with PA8 and wait about 30 seconds with no one touching the board. Pass when you see, three times in a row:

```
APP: simulating a hang
BL: start
BL: reset cause: WATCHDOG ...
```

with `trials` falling 2, 1, 0, and finally:

```
BL: trials used up, rollback to slot X
BL: jump to slot X
APP: slot X running, notebook says slot X CONFIRMED trials=0
```

Restore good images in both slots afterwards.


### T7: An update that arrives corrupt is refused at once

Flash `slot_y_bad_firmware.bin` into the inactive slot Y, then arm a trial with PA8 (Y goes on trial).
Pass when:

BL: PA8 held, arming TRIAL on slot Y with 3 trials
BL: seq=N slot=Y TRIAL trials=3
BL: trial attempt, left after this one: 2
BL: verify slot Y -> 6
BL: slot Y bad, trying slot X
BL: verify slot X -> 0
BL: saved: slot X CONFIRMED
BL: jump to slot X

The next reset says `slot=X CONFIRMED trials=0`.

## Result log

| Date | Step or commit | T0 | T1 | T2 | T3 | T4 | T5 | T6 | Notes |
|---|---|---|---|---|---|---|---|---|---|
| | baseline | | | | | | | | |