#include "main.h"
#include "port.h"
#include <string.h>

/*
 * Port for the STM32F103C8 (Blue Pill).
 *   flash : erased in 1 KB pages, programmed in 16-bit halves (the HAL does this)
 *   RAM   : 20 KB at 0x20000000
 *   clock : the bootloader runs on the 8 MHz internal oscillator
 *   watchdog clock (LSI): about 40 kHz
 */

#define PORT_RAM_BASE    0x20000000U
#define PORT_RAM_SIZE    (20U * 1024U)
#define PORT_LSI_HZ      40000U

/* ---- Flash ---------------------------------------------------------------- */

int port_flash_erase(uint32_t addr, uint32_t len)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_error = 0;
    HAL_StatusTypeDef st;

    if (len == 0U)
    {
        return 0;
    }

    HAL_FLASH_Unlock();

    erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = addr;
    erase.NbPages     = (len + FLASH_PAGE_SIZE - 1U) / FLASH_PAGE_SIZE;   /* round up */
    st = HAL_FLASHEx_Erase(&erase, &page_error);

    HAL_FLASH_Lock();

    return (st == HAL_OK) ? 0 : 1;
}

int port_flash_write(uint32_t addr, const void *data, uint32_t len)
{
    const uint8_t *src = (const uint8_t *)data;
    HAL_StatusTypeDef st = HAL_OK;

    HAL_FLASH_Unlock();

    for (uint32_t i = 0; (st == HAL_OK) && (i < len); i += 4U)
    {
        uint32_t word = 0xFFFFFFFFU;                 /* unused bytes of the last word stay erased */
        uint32_t n    = ((len - i) >= 4U) ? 4U : (len - i);

        memcpy(&word, src + i, n);
        st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i, word);
    }

    HAL_FLASH_Lock();

    return (st == HAL_OK) ? 0 : 1;
}

/* ---- Serial log output (USART1, PA9, transmit only) ----------------------- */

void port_log_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    /* PA9 = USART1 TX: alternate function, push-pull */
    gpio.Pin   = GPIO_PIN_9;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* The bootloader runs on the 8 MHz internal clock:
     * baud = 8,000,000 / 69 = about 115,942 (0.6 % from 115,200: fine) */
    USART1->BRR = 69;

    /* TE = transmitter enable, UE = USART enable */
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;
}

void port_log_putc(char c)
{
    while ((USART1->SR & USART_SR_TXE) == 0U)        /* wait until the data register is free */
    {
    }
    USART1->DR = (uint8_t)c;
}

void port_log_flush(void)
{
    while ((USART1->SR & USART_SR_TC) == 0U)         /* TC = transmission complete */
    {
    }
}

/* ---- Starting the application --------------------------------------------- */

int port_ram_contains(uint32_t addr)
{
    return (addr > PORT_RAM_BASE) && (addr <= (PORT_RAM_BASE + PORT_RAM_SIZE));
}

void port_start_app(uint32_t fw_addr)
{
    /* The first two words of the firmware are its vector table entries:
     *   word 0 = initial stack pointer
     *   word 1 = address of its Reset_Handler (first instruction)        */
    uint32_t appStack = *(volatile uint32_t *)fw_addr;
    uint32_t appReset = *(volatile uint32_t *)(fw_addr + 4U);

    __disable_irq();

    /* Stop SysTick */
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    /* The firmware's interrupts must use ITS vector table */
    SCB->VTOR = fw_addr;

    __set_MSP(appStack);
    __enable_irq();

    ((void (*)(void))appReset)();
}

/* ---- Time ----------------------------------------------------------------- */

uint32_t port_tick_ms(void)
{
    return HAL_GetTick();
}

void port_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

/* ---- Watchdog (the independent watchdog, IWDG) ---------------------------- */

void port_wdt_start(uint32_t timeout_ms)
{
    /* The watchdog clock is divided by 256 (PR = 6), so one count lasts 256 / 40000 s. */
    uint32_t reload = (timeout_ms * PORT_LSI_HZ) / (256U * 1000U);

    if (reload < 1U)
    {
        reload = 1U;
    }
    if (reload > 0xFFFU)
    {
        reload = 0xFFFU;                                  /* the reload register is 12 bits */
    }

    /* While a debugger has the CPU halted (a breakpoint), freeze the watchdog
     * too, or it would keep resetting the chip while you look around. */
    __HAL_DBGMCU_FREEZE_IWDG();

    IWDG->KR  = 0xCCCCU;                /* START the watchdog (this also turns its clock on) */
    IWDG->KR  = 0x5555U;                /* allow the next two writes                          */
    IWDG->PR  = 6U;                     /* divide its clock by 256                            */
    IWDG->RLR = reload;                 /* count this many ticks before resetting the chip    */

    for (uint32_t i = 0; (IWDG->SR != 0U) && (i < 200000U); i++)
    {
        /* wait until the new values are accepted (with a safety limit) */
    }

    IWDG->KR  = 0xAAAAU;                /* load the counter: the clock starts counting down   */
}

void port_wdt_feed(void)
{
    IWDG->KR = 0xAAAAU;                 /* "I am alive": the counter goes back to full */
}