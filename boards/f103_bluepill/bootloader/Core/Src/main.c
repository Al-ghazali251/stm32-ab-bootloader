#include "main.h"

/* USER CODE BEGIN Includes */
#include "bl_boot.h"
#include "bl_bootinfo.h"
#include "bl_log.h"
#include "boot_info.h"
/* USER CODE END Includes */

static void MX_GPIO_Init(void);

int main(void)
{
    HAL_Init();
    MX_GPIO_Init();

    /* USER CODE BEGIN 2 */

    log_init();
    log_str("\nBL: start\n");

    /* WHY did the chip restart? The reset flags are in RCC->CSR. */
    {
        uint32_t csr = RCC->CSR;

        log_str("BL: reset cause:");
        if (csr & RCC_CSR_IWDGRSTF) { log_str(" WATCHDOG"); }
        if (csr & RCC_CSR_SFTRSTF)  { log_str(" software"); }
        if (csr & RCC_CSR_PORRSTF)  { log_str(" power-on"); }
        if (csr & RCC_CSR_PINRSTF)  { log_str(" pin"); }
        log_str("\n");

        RCC->CSR |= RCC_CSR_RMVF;           /* clear the flags for the next reset */
    }

    /* PC13 (active-low): 3 quick blinks = the bootloader ran */
    for (int i = 0; i < 6; i++)
    {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        HAL_Delay(100);
    }

    /* ---- TEST HARNESS: hold PA8 to GND while the board starts ----
     * pretends "a new image just arrived in the OTHER slot":
     * the notebook is changed to  TRIAL, other slot, BOOT_TRIALS_DEFAULT trials.
     * Hold the wire from before the reset until the 3 quick blinks end,
     * then LET GO, or the next reset arms it again. */
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8) == GPIO_PIN_RESET)
    {
        boot_info_t bi;

        bootinfo_load(&bi);
        bi.boot_slot   = (bi.boot_slot == BOOT_SLOT_A) ? BOOT_SLOT_B : BOOT_SLOT_A;
        bi.state       = BOOT_STATE_TRIAL;
        bi.trials_left = BOOT_TRIALS_DEFAULT;
        bootinfo_save(&bi);

        log_str("BL: PA8 held, arming TRIAL on slot ");
        log_str(bi.boot_slot == BOOT_SLOT_A ? "A" : "B");
        log_str(" with ");
        log_dec(BOOT_TRIALS_DEFAULT);
        log_str(" trials\n");
    }

    /* Choose a slot from the boot info, verify it, and jump.
     * This returns ONLY if no slot could be booted. */
    int err = boot_run();

    /* USER CODE END 2 */

    while (1)
    {
        /* USER CODE BEGIN 3 */

        /* Nothing could be booted. Blink PA4 'err' times, pause, repeat.
         * 1 = no magic, 2 = header version, 3 = header CRC, 4 = link address,
         * 5 = size, 6 = firmware CRC, 7 = jump returned */
        for (int i = 0; i < err * 2; i++)
        {
            HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_4);
            HAL_Delay(150);
        }
        HAL_Delay(1000);

        /* USER CODE END 3 */
    }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);   /* PC13 LED off */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);  /* PA4 LED off  */

    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    GPIO_InitStruct.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PA8: input with the internal pull-up (reads high until you touch it to GND) */
    GPIO_InitStruct.Pin  = GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
    }
}
