#include "main.h"
#include "app_boot.h"
#include "bl_bootinfo.h"
#include "boot_info.h"

/* ---------------------------------------------------------------------
 * TEST ONLY: set to 1 to build a "broken" image that hangs about 2 s after
 * it starts, so you can watch the watchdog reset it and the trial counter
 * run out. Set it back to 0 for a normal, healthy build.
 * --------------------------------------------------------------------- */
#define SIMULATE_HANG   1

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

extern UART_HandleTypeDef huart1;       /* created in main.c */

static uint32_t start_ms;
static uint8_t  started = 0;
static uint8_t  done    = 0;

/* Send a text line over USART1 */
static void say(const char *s)
{
    uint16_t n = 0;

    while (s[n] != '\0')
    {
        n++;
    }
    HAL_UART_Transmit(&huart1, (uint8_t *)s, n, 100);
}

/* ---- Watchdog (the independent watchdog, IWDG) --------------------- */

static void wdt_start(void)
{
    /* While a debugger has the CPU halted (a breakpoint), freeze the watchdog
     * too, or it would keep resetting the chip while you look around. */
    __HAL_DBGMCU_FREEZE_IWDG();

    IWDG->KR  = 0xCCCCU;                /* START the watchdog (this also turns its clock on) */
    IWDG->KR  = 0x5555U;                /* allow the next two writes                          */
    IWDG->PR  = 6U;                     /* divide its ~40 kHz clock by 256                    */
    IWDG->RLR = 625U;                   /* count 625 ticks: about 4 seconds                   */

    for (uint32_t i = 0; (IWDG->SR != 0U) && (i < 200000U); i++)
    {
        /* wait until the new values are accepted (with a safety limit) */
    }

    IWDG->KR  = 0xAAAAU;                /* load the counter: the clock starts counting down   */
}

static void wdt_feed(void)
{
    IWDG->KR = 0xAAAAU;                 /* "I am alive": the counter goes back to full */
}

void app_delay(uint32_t ms)
{
    while (ms > 0U)
    {
        uint32_t step = (ms > 100U) ? 100U : ms;

        HAL_Delay(step);
        wdt_feed();
        ms -= step;
    }
}

/* ---- Boot info ------------------------------------------------------ */

void app_boot_init(void)
{
    boot_info_t bi;

    say("APP: slot " MY_SLOT_NAME " running, notebook says ");

    if (bootinfo_load(&bi))
    {
        char digit[2] = { '?', '\0' };

        if (bi.trials_left <= 9U)
        {
            digit[0] = (char)('0' + bi.trials_left);
        }

        say("slot ");
        say(bi.boot_slot == BOOT_SLOT_A ? "A" : "B");
        say(bi.state == BOOT_STATE_TRIAL ? " TRIAL trials=" : " CONFIRMED trials=");
        say(digit);
    }
    else
    {
        say("nothing");
    }

    say("\r\n");

    wdt_start();
    say("APP: watchdog started (about 4 s)\r\n");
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
        start_ms = HAL_GetTick();
        started  = 1;
        return;
    }

#if SIMULATE_HANG
    /* TEST ONLY: stop doing anything, and stop feeding the watchdog */
    if ((HAL_GetTick() - start_ms) > 2000U)
    {
        say("APP: simulating a hang\r\n");
        while (1)
        {
        }
    }
#endif

    if ((HAL_GetTick() - start_ms) < CONFIRM_AFTER_MS)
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
            say("APP: slot " MY_SLOT_NAME " confirmed\r\n");
        }
        else
        {
            say("APP: confirm FAILED (flash write)\r\n");
        }
    }
}
