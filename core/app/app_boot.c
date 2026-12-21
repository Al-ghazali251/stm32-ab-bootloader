#include "app_boot.h"
#include "bl_bootinfo.h"
#include "bl_log.h"
#include "boot_info.h"
#include "port.h"

/* ---------------------------------------------------------------------
 * TEST ONLY: set to 1 to build a "broken" image that hangs about 2 s after
 * it starts, so you can watch the watchdog reset it and the trial counter
 * run out. Set it back to 0 for a normal, healthy build.
 * --------------------------------------------------------------------- */
#define SIMULATE_HANG   0

/* Which slot is THIS build for? The symbol comes from the build configuration. */
#if defined(SLOT_A)
#define MY_SLOT        BOOT_SLOT_A
#define MY_SLOT_NAME   "A"
#elif defined(SLOT_B)
#define MY_SLOT        BOOT_SLOT_B
#define MY_SLOT_NAME   "B"
#else
#define MY_SLOT        0xFFFFFFFFU      /* old Debug build: it never confirms */
#define MY_SLOT_NAME   "?"
#endif

/* How long the app must run before it says "I am fine" */
#define CONFIRM_AFTER_MS   5000U

/* If the app stops feeding the watchdog for about this long, the chip resets */
#define WDT_TIMEOUT_MS     4000U

static uint32_t start_ms;
static uint8_t  started = 0;
static uint8_t  done    = 0;

static void (*idle_hook)(void);

void app_set_idle_hook(void (*fn)(void))
{
    idle_hook = fn;
}

/* Like a plain delay, but every 10 ms it feeds the watchdog and calls the idle
 * hook (if one is set), so serial input is read often even during long waits */
void app_delay(uint32_t ms)
{
    while (ms > 0U)
    {
        uint32_t step = (ms > 10U) ? 10U : ms;

        port_delay_ms(step);
        port_wdt_feed();
        if (idle_hook != 0)
        {
            idle_hook();
        }
        ms -= step;
    }
}

void app_boot_init(void)
{
    boot_info_t bi;

    log_str("APP: slot " MY_SLOT_NAME " running, notebook says ");

    if (bootinfo_load(&bi))
    {
        log_str("slot ");
        log_str(bi.boot_slot == BOOT_SLOT_A ? "A" : "B");
        log_str(bi.state == BOOT_STATE_TRIAL ? " TRIAL trials=" : " CONFIRMED trials=");
        log_dec(bi.trials_left);
    }
    else
    {
        log_str("nothing");
    }

    log_str("\n");

    port_wdt_start(WDT_TIMEOUT_MS);
    log_str("APP: watchdog started (about 4 s)\n");
}

void app_boot_task(void)
{
    boot_info_t bi;

    if (done)
    {
        return;
    }

    /* The first call only starts the clock */
    if (!started)
    {
        start_ms = port_tick_ms();
        started  = 1;
        return;
    }

#if SIMULATE_HANG
    /* TEST ONLY: stop doing anything, and stop feeding the watchdog */
    if ((port_tick_ms() - start_ms) > 2000U)
    {
        log_str("APP: simulating a hang\n");
        while (1)
        {
        }
    }
#endif

    if ((port_tick_ms() - start_ms) < CONFIRM_AFTER_MS)
    {
        return;                              /* not healthy for long enough yet */
    }

    done = 1;                                /* one attempt only */

    if (bootinfo_load(&bi) == 0)
    {
        return;                              /* no valid record: nothing to confirm */
    }

    /* Confirm ONLY if the notebook says THIS slot is the one on trial */
    if (bi.state == BOOT_STATE_TRIAL && bi.boot_slot == MY_SLOT)
    {
        bi.state       = BOOT_STATE_CONFIRMED;
        bi.trials_left = 0U;

        if (bootinfo_save(&bi) == 0)
        {
            log_str("APP: slot " MY_SLOT_NAME " confirmed\n");
        }
        else
        {
            log_str("APP: confirm FAILED (flash write)\n");
        }
    }
}

int app_boot_my_slot(void)
{
    if (MY_SLOT == BOOT_SLOT_A) { return 0; }
    if (MY_SLOT == BOOT_SLOT_B) { return 1; }
    return -1;
}

uint32_t app_boot_progress_pct(void)
{
    uint32_t elapsed;

    if (done)     { return 100U; }
    if (!started) { return 0U; }

    elapsed = port_tick_ms() - start_ms;
    if (elapsed >= CONFIRM_AFTER_MS) { return 100U; }
    return (elapsed * 100U) / CONFIRM_AFTER_MS;
}
