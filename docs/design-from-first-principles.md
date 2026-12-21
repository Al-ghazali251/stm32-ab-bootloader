# How an A/B bootloader is built, from first principles

This page explains **why** the project looks the way it does. It starts with one problem and adds one idea at a time. Each idea exists because the previous design had a hole. If you read it in order, you could rebuild the whole project yourself without looking at the code.

The page uses the Nucleo-F446RE numbers, but nothing here depends on that chip.

Contents:

1. The problem
2. First idea: a small program that starts first
3. How one program starts another
4. Why the application needs its own address
5. Second idea: two copies
6. Third idea: do not trust a slot, check it
7. Fourth idea: a notebook that survives power cuts
8. Fifth idea: try the new one on probation
9. Sixth idea: let the application prove it is healthy
10. Seventh idea: a watchdog for the hangs the application cannot report
11. Why `core/` and `port/` are separate
12. What this design does not protect against

---

## 1. The problem

A microcontroller holds its program in **flash memory**. To update the program you erase flash and write new bytes. That takes time (erasing one 128 KB sector on this chip can take up to about a second), and during that time the old program is gone and the new one is incomplete.

Now imagine the power fails, or the cable falls out, or the new program simply has a bug and does nothing useful. The device has **no working program** and no way to fix itself. In the field, that device is a brick. Someone has to go to it with a programmer.

The goal of this project: **an update must never be able to leave the device dead.** Everything below follows from that sentence.

---

## 2. First idea: a small program that starts first

On every reset, a microcontroller reads two numbers from the very start of flash (address `0x08000000`) and begins running. If the first program in flash is a **tiny, simple program that almost never changes**, then that program can decide what happens next.

That tiny program is the **bootloader**. Its job is not to do anything useful for the user. Its job is to start the real program, the **application**, and to be careful about it. Because it is small and is not updated with the application, it is far less likely to be broken by an update.

In this project the bootloader takes the first 32 KB (`0x08000000` to `0x08008000`). It actually uses under 4 KB. The rest is spare room, because the chip erases flash in sectors and the first two sectors are 16 KB each.

---

## 3. How one program starts another

This is the first thing to understand, because the whole project rests on it.

When an ARM Cortex-M chip resets, it reads **two 32-bit words** from the start of its vector table:

- word 0: the initial value of the **stack pointer** (where the stack starts, in RAM),
- word 1: the address of the **reset handler** (the first function to run).

Then it loads the stack pointer, and jumps to the reset handler.

The bootloader can do exactly the same by hand to start an application that lives somewhere else. For an application at address `A`, it has to:

1. read the stack pointer value from `A`,
2. read the reset handler address from `A + 4`,
3. tell the chip where the application's vector table is, by writing `A` to the register **VTOR**. Interrupts look up their handlers through this table. If you forget this step, the first interrupt jumps into the *bootloader's* handler and the program misbehaves in a way that is very hard to understand,
4. load the stack pointer (`MSP`) with the value from step 1,
5. jump to the address from step 2.

Two cleanups come before that, and they are easy to forget:

- **Stop SysTick** (the 1 ms timer the bootloader used). Otherwise it fires inside the application before the application has set up anything.
- **Clear all pending and enabled interrupts** in the NVIC, for the same reason.

You will find this in `port_start_app()` in `boards/f446_nucleo/port/port_f446.c`.

Before jumping, the bootloader also checks that the stack pointer value points into RAM. If word 0 is garbage (for example `0xFFFFFFFF` from empty flash), jumping would crash instantly. That check is the first cheap defence.

---

## 4. Why the application needs its own address

Code contains addresses. A function call, a pointer to a table, the location of a variable: all of these are numbers fixed **when the program is linked**. A program linked to run at `0x08020200` stops working if you copy it to `0x08040200`, because its internal addresses still point at the old place.

So an application must be **built for the address it will run from.** The linker script says where. This project has two linker scripts, `app_slot_a.ld` and `app_slot_b.ld`, which differ only in the start address. The same source code is compiled twice.

This is also why a later check (section 6) asks "was this image built for the slot it is sitting in?"

The first 512 bytes of each slot are reserved for a **header** (section 6), so the firmware itself starts at `slot address + 0x200`. That is why the linker scripts start at `0x08020200` and `0x08040200`, and why a slot has 127.5 KB for code, not 128.

---

## 5. Second idea: two copies

Now the real idea. Keep **two** slots, each able to hold a complete application:

```
slot A   the one that works (today)
slot B   the one being updated
```

An update is always written to the slot that is **not running**. While you write, the running slot is untouched, so a power cut mid-write damages only the idle slot. The device simply restarts from the good one.

Only after the new copy is completely written and looks right does the device switch over. This is the "A/B" in the name. The two slots do not have fixed roles: whichever is running can be called the active one, and the other one receives the next update.

Two slots cost flash space (here 2 x 128 KB). The price buys the guarantee that there is always one complete program somewhere.

The flash map this gives, with the numbers and where each piece lives:

| Piece | Address | Size |
|---|---|---|
| Bootloader | `0x08000000` | 32 KB |
| Boot info page 0 | `0x08008000` | 16 KB |
| Boot info page 1 | `0x0800C000` | 16 KB |
| Slot A | `0x08020000` | 128 KB |
| Slot B | `0x08040000` | 128 KB |

(The boot info pages are explained in section 7.)

---

## 6. Third idea: do not trust a slot, check it

Having two slots helps only if the bootloader can tell a **good** slot from a **bad** one. A slot may be empty, half-written, written for the wrong slot, or corrupted. Jumping into any of those crashes the device, and then the second slot did not help.

So every image carries a **header**, and the bootloader checks it before jumping. The header is 512 bytes, placed in front of the firmware by the tool `make_image.py`. It holds:

| Field | Why it is there |
|---|---|
| Magic number `0x41423031` (ASCII "AB01") | An empty slot reads `0xFF` everywhere. This number says "someone wrote an image here on purpose". |
| Header version | So a later bootloader can recognise an image layout it does not understand and refuse it instead of misreading it. |
| Link address | The address the image was built for (section 4). Catches an image of slot A written into slot B. |
| Firmware size | Tells the bootloader how many bytes to checksum. Also checked against the slot size. |
| Firmware CRC-32 | A checksum of all the firmware bytes. Catches a half-written or corrupted image. |
| Firmware version | A number for you, and shown on the screen. |
| Header CRC-32 | A checksum of the header itself, so a damaged header cannot send the bootloader reading nonsense sizes. |

The bootloader runs six checks, in this order, and the result is a number. **0 means good**; anything else names the first check that failed:

| Code | Check that failed |
|---|---|
| 1 | no magic number (the slot is empty or not an image) |
| 2 | header version unknown |
| 3 | header CRC wrong |
| 4 | link address is not this slot's address |
| 5 | firmware size impossible |
| 6 | firmware CRC wrong |

The order matters. The cheap checks come first, and the size is only trusted after the header CRC proves the header is intact. The expensive one, the CRC of the whole firmware, comes last.

A **CRC-32** is a number computed from all the bytes in a way that changes if even one bit changes. It protects against accidents (a partial write, a flash error). It does **not** protect against a person who wants to cheat: they can recompute the CRC. That needs signatures, which are on the roadmap.

---

## 7. Fourth idea: a notebook that survives power cuts

Two slots and a checker are not enough. The bootloader also has to remember **which slot is the one to run**, and later (section 8) how many tries a new image has left. That memory must survive power-off, so it must live in flash. Call it the **notebook**.

Writing in flash is awkward, and that shapes the design:

- Flash can only change bits from `1` to `0` by writing. To get a `1` back, you must **erase a whole sector**, which sets every bit in it to `1`.
- Erasing takes time, and a power cut in the middle leaves the sector in an undefined state.

If the notebook were one record in one sector, a power cut while rewriting it could destroy the only copy. The device would not know which slot to run.

So the notebook uses **two pages** that take turns. Each record contains:

- the **slot** that is active,
- the state (**CONFIRMED** or **TRIAL**) and the **trials left**,
- a **sequence number** that goes up by one with every save,
- a **CRC** over the record.

To save, the bootloader writes the new record (with `seq + 1`) into the page that is **not** the current one, and only then does the old page become obsolete. To read, it looks at both pages, throws away any whose CRC is wrong, and takes the one with the **highest sequence number**.

Walk through a power cut:

- Cut *before* the new record is complete: its CRC is wrong, it is ignored, and the old record (still intact in the other page) wins. The save simply "did not happen".
- Cut *after* the new record is complete: its CRC is right and its `seq` is higher, so it wins.

There is never a moment with no valid record. That is the whole trick, and it is the same trick journalling filesystems use.

A normal boot writes nothing. So the sequence number stays the same across ordinary resets, and the flash wears only when something real happens (an update, a switch, a rollback).

Each notebook page is a whole sector (16 KB) because a sector is the smallest piece the chip can erase. Only a few bytes of it are used.

---

## 8. Fifth idea: try the new one on probation

A new image can pass every check in section 6 and still be bad. The checksum only says the bytes arrived as written. It cannot say the program **works**. A program may start and then crash, or hang, or fail to bring up its peripherals.

So a new image is not trusted at once. It runs **on trial**:

1. The notebook is changed to: active slot = the new one, state = **TRIAL**, trials left = **3**.
2. On each boot of a trial slot, the bootloader **crosses off one try, saves that, and only then jumps**.
3. If the application proves itself healthy (next section), the notebook becomes CONFIRMED and counting stops.
4. If the tries run out before that, the bootloader **rolls back** to the other slot, the one that is known to be good, and saves that choice.

The order in step 2 is deliberate, and it is the part people get wrong. If the bootloader crossed off the try *after* the application started, an image that crashes at its very first instruction would never be counted. The device would reboot forever on a bad image. Crossing off *before* the jump means every attempt is counted, no matter how the attempt ends.

The same idea applies in the bootloader's other decision: if the active slot fails the six checks, the bootloader **switches to the other slot in the same boot**, saves that, and jumps. The device recovers without a reset or a human. Only when both slots are bad does it stop and blink the error code on the LED.

---

## 9. Sixth idea: let the application prove it is healthy

Who decides that a trial image is "healthy"? Only the application can, because only it knows if it is working.

The rule here is simple and deliberately modest: **if the application is still running after 5 seconds, it tells the bootloader's notebook "I am fine, make me CONFIRMED".** This is done by `app_boot_task()` in `core/app/app_boot.c`, which the application calls inside its main loop.

Five seconds is a choice, not a law. It is long enough to catch a crash at start-up and short enough to be convenient. A real product would add its own health checks before confirming, for example "the sensor answered" or "the network connected". The hook is there for that.

A sensible side effect: because the app confirms itself, the bootloader needs no knowledge of what "healthy" means for your product.

---

## 10. Seventh idea: a watchdog for the hangs nobody can report

Section 9 handles an image that crashes (the board resets, the try is counted). It does **not** handle an image that **hangs**: stuck in a loop, interrupts off, doing nothing, never crashing. Nothing resets the board, so the try is never used up, and the bootloader never gets control again. A hang on a trial image would stall the device forever.

The answer is a **hardware watchdog**. It is a timer inside the chip, separate from the CPU, that resets the whole chip when it reaches zero unless the program keeps resetting it ("feeding" it). A healthy program feeds it regularly. A hung one does not, so the chip resets itself.

In this project the independent watchdog (IWDG) is set to about **4 seconds** by the application. A hung image is reset 4 seconds later, the bootloader runs, the try is counted, and after three of these the bootloader rolls back. The log shows `reset cause: WATCHDOG`.

Two practical rules follow:

- the application must feed the watchdog while it works. `app_delay()` does that for you. A plain delay of more than about 4 seconds would look like a hang;
- long flash operations (an erase can take up to about a second per sector) feed the watchdog while they wait. See `port_flash_erase` in the F446 port.

The bootloader itself is **not** under the watchdog. Once started, a watchdog cannot be stopped by software, so if the bootloader started it, the application would inherit a timer it does not know about. It is the application's job to start it, which also means a hang inside the bootloader would not recover on its own. That is listed as a limitation.

---

## 11. Why `core/` and `port/` are separate

Look at what has been decided so far: the header layout, the six checks, the notebook with two pages, the trial counter, the rollback, the confirm rule. **None of it depends on which chip you use.** It is all logic about bytes and counters.

What *does* depend on the chip:

- how to erase and write flash (sector sizes differ: the Blue Pill erases 1 KB pages, the F446 erases 16 KB to 128 KB sectors),
- how to print a character to the log,
- how to read a millisecond timer,
- how to start the watchdog and feed it,
- how to jump to the application (section 3),
- where the slots and notebook pages are in the flash map.

So the project is split:

- **`core/`** holds the logic and calls a small set of functions it never defines: `port_flash_erase`, `port_flash_write`, `port_putc`, `port_tick_ms`, `port_wdt_start`, `port_wdt_feed`, `port_start_app` and so on. They are declared in `core/common/port.h`.
- **`boards/<board>/port/`** implements those functions for one chip, plus `flash_layout.h` with that chip's addresses.

The proof that the split works: the **Blue Pill (STM32F103)** version was written first. The **Nucleo (STM32F446)** port was then added by writing a new `port_f446.c` and a new flash layout. The core was reused, with only small additions (the screen support, which is optional). Another chip means another port, not another bootloader.

The same idea explains the optional touch screen. Its code (`core/app/app_hmi.c`) is chip-independent and is compiled only when `APP_HMI_ENABLE` is set. The serial port it needs is part of the F446 port.

---

## 12. What this design does not protect against

A design is easier to trust when it says where it stops:

- **Attackers.** CRC-32 detects accidents only. Anyone can build an image with a valid CRC. Signed images are the next step.
- **A confirmed image that starts hanging later.** The watchdog resets it, but the bootloader keeps booting it, because the notebook says CONFIRMED. A fallback to the other slot after repeated watchdog resets is planned.
- **Updating the bootloader itself.** It is not updated in the field and is not write-protected. If it is damaged, a programmer is needed.
- **Both slots bad.** The bootloader stops and blinks the code. A programmer is needed.
- **Getting the image onto the device.** Today the image is written with an ST-LINK. Receiving it over a wire (UART, then GSM or CAN) is the next piece, and the A/B machinery here is what will make that safe.

---

## Where to look in the code

| Idea | Section here | File |
|---|---|---|
| Jump to the application | 3 | `core/boot/bl_jump.c` (stack check), `boards/f446_nucleo/port/port_f446.c` (`port_start_app`) |
| Header and image tool | 6 | `core/boot/slot_header.h`, `make_image.py` |
| The six checks | 6 | `core/boot/bl_slot.c` |
| The notebook | 7 | `core/common/bl_bootinfo.c`, `boot_info.h` |
| Boot decision, trials, rollback | 8 | `core/boot/bl_boot.c` |
| Confirm after healthy running, watchdog feeding | 9, 10 | `core/app/app_boot.c` |
| The port interface | 11 | `core/common/port.h` |
| Flash map | 5 | `boards/*/port/flash_layout.h` |

To see all of this happen on a real board, follow the [step-by-step tutorial](tutorial.md).

*Acknowledgement:* the first steps (jumping to an application, a magic number, a CRC check) were learned from the ControllersTech STM32 Custom Bootloader series. The A/B slots, the notebook, the trials and rollback, the watchdog and the port layer were built on top of that.
