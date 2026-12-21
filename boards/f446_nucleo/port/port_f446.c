/*
 * port_f446.c : the Nucleo-F446RE side of the port.h contract.
 *
 * Written straight against the chip's registers (CMSIS only, no HAL), so the
 * whole project builds with nothing but the compiler and ST's register header.
 * Clock: the default 16 MHz internal oscillator (HSI). No PLL, so the numbers
 * below (baud rate, tick) are exact and easy to check.
 */
#include <string.h>
#include "stm32f4xx.h"
#include "port.h"
#include "board_f446.h"
#include "flash_layout.h"

#define PORT_RAM_BASE    0x20000000UL
#define PORT_RAM_SIZE    (128UL * 1024UL)       /* SRAM1 112 KB + SRAM2 16 KB */
#define PORT_CPU_HZ      16000000UL
#define PORT_LSI_HZ      32000UL                /* F4 watchdog clock, about 32 kHz */

/* ------------------------------------------------------------ tick ---- */
static volatile uint32_t g_ms;

void SysTick_Handler(void)
{
    g_ms++;
}

void board_init(void)
{
    SysTick->LOAD = (PORT_CPU_HZ / 1000UL) - 1UL;      /* 1 ms */
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_ENABLE_Msk;
}

uint32_t port_tick_ms(void)
{
    return g_ms;
}

void port_delay_ms(uint32_t ms)
{
    uint32_t start = g_ms;
    while ((uint32_t)(g_ms - start) < ms)
    {
    }
}

/* ------------------------------------------------------------ flash --- */
/* Sector table of the F446: start address and size of each of the 8 sectors */
static const uint32_t sec_start[8] = {
    0x08000000UL, 0x08004000UL, 0x08008000UL, 0x0800C000UL,
    0x08010000UL, 0x08020000UL, 0x08040000UL, 0x08060000UL
};
static const uint32_t sec_size[8] = {
    0x4000UL, 0x4000UL, 0x4000UL, 0x4000UL,
    0x10000UL, 0x20000UL, 0x20000UL, 0x20000UL
};

static void flash_unlock(void)
{
    if (FLASH->CR & FLASH_CR_LOCK)
    {
        FLASH->KEYR = 0x45670123UL;
        FLASH->KEYR = 0xCDEF89ABUL;
    }
}

static void flash_lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

/* Wait until the flash is not busy. Feeds the watchdog while waiting,
 * because erasing a 128 KB sector can take over a second. */
static int flash_wait(void)
{
    while (FLASH->SR & FLASH_SR_BSY)
    {
        port_wdt_feed();
    }
    /* any error flag set? */
    if (FLASH->SR & (FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR))
    {
        FLASH->SR = FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR;
        return -1;
    }
    return 0;
}

int port_flash_erase(uint32_t addr, uint32_t len)
{
    uint32_t end = addr + len;
    int result = 0;

    if (len == 0U || addr < sec_start[0] || end > FLASH_END_ADDR)
    {
        return -1;
    }

    flash_unlock();
    flash_wait();

    for (uint32_t s = 0; s < 8U && result == 0; s++)
    {
        uint32_t s_end = sec_start[s] + sec_size[s];

        if (sec_start[s] >= end || s_end <= addr)
        {
            continue;                                   /* sector not touched */
        }

        FLASH->CR &= ~(FLASH_CR_PSIZE | FLASH_CR_SNB);
        FLASH->CR |= FLASH_CR_PSIZE_1;                  /* 32-bit steps (2.7 - 3.6 V) */
        FLASH->CR |= FLASH_CR_SER | (s << FLASH_CR_SNB_Pos);
        FLASH->CR |= FLASH_CR_STRT;
        result = flash_wait();
        FLASH->CR &= ~(FLASH_CR_SER | FLASH_CR_SNB);
    }

    flash_lock();
    return result;
}

int port_flash_write(uint32_t addr, const void *data, uint32_t len)
{
    const uint8_t *src = (const uint8_t *)data;
    int result = 0;

    if (addr < sec_start[0] || (addr + len) > FLASH_END_ADDR || (addr & 3U) != 0U)
    {
        return -1;
    }

    flash_unlock();
    flash_wait();

    FLASH->CR &= ~FLASH_CR_PSIZE;
    FLASH->CR |= FLASH_CR_PSIZE_1;
    FLASH->CR |= FLASH_CR_PG;

    while (len > 0U && result == 0)
    {
        uint32_t word = 0xFFFFFFFFUL;                   /* pad a short tail with 0xFF */
        uint32_t n = (len >= 4U) ? 4U : len;

        memcpy(&word, src, n);
        *(volatile uint32_t *)addr = word;
        result = flash_wait();

        addr += 4U;
        src  += n;
        len  -= n;
    }

    FLASH->CR &= ~FLASH_CR_PG;
    flash_lock();
    return result;
}

/* ------------------------------------------------------------- log ---- */
/* USART2 on PA2 (alternate function 7) is wired to the ST-LINK virtual COM port */
void port_log_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;                                 /* let the clock settle */

    GPIOA->MODER   &= ~(3UL << (2U * 2U));
    GPIOA->MODER   |=  (2UL << (2U * 2U));              /* PA2: alternate function */
    GPIOA->AFR[0]  &= ~(0xFUL << (2U * 4U));
    GPIOA->AFR[0]  |=  (7UL   << (2U * 4U));            /* AF7 = USART2 */

    USART2->BRR = 139;                                  /* 16 MHz / 115200 = 138.9 */
    USART2->CR1 = USART_CR1_TE | USART_CR1_UE;
}

void port_log_putc(char c)
{
    while ((USART2->SR & USART_SR_TXE) == 0U)
    {
    }
    USART2->DR = (uint8_t)c;
}

void port_log_flush(void)
{
    while ((USART2->SR & USART_SR_TC) == 0U)
    {
    }
}

/* ------------------------------------------------------------- ram ---- */
int port_ram_contains(uint32_t addr)
{
    /* a stack pointer may equal the top-of-RAM address */
    return (addr > PORT_RAM_BASE) && (addr <= (PORT_RAM_BASE + PORT_RAM_SIZE));
}

/* ---------------------------------------------------------- start app - */
void port_start_app(uint32_t fw_addr)
{
    uint32_t appStack = *(volatile uint32_t *)fw_addr;
    uint32_t appReset = *(volatile uint32_t *)(fw_addr + 4U);
    void (*reset)(void) = (void (*)(void))appReset;

    __disable_irq();

    SysTick->CTRL = 0;                                  /* stop SysTick */
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    for (uint32_t i = 0; i < 8U; i++)                   /* no pending interrupts carry over */
    {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    SCB->VTOR = fw_addr;
    __DSB();
    __ISB();
    __set_MSP(appStack);
    __enable_irq();

    reset();
    while (1) { }
}

/* ------------------------------------------------------- watchdog ----- */
void port_wdt_start(uint32_t timeout_ms)
{
    uint32_t reload = (timeout_ms * PORT_LSI_HZ) / (256UL * 1000UL);   /* prescaler 256 */
    uint32_t guard = 200000UL;

    if (reload < 1U)      { reload = 1U; }
    if (reload > 0xFFFU)  { reload = 0xFFFU; }

    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP;     /* pause the watchdog at breakpoints */

    IWDG->KR  = 0xCCCC;                                 /* start (cannot be stopped again) */
    IWDG->KR  = 0x5555;                                 /* allow writes to PR and RLR */
    IWDG->PR  = 6;                                      /* divide by 256 */
    IWDG->RLR = reload;
    while (IWDG->SR != 0U && guard-- > 0U)
    {
    }
    IWDG->KR  = 0xAAAA;                                 /* load the counter */
}

void port_wdt_feed(void)
{
    IWDG->KR = 0xAAAA;
}

/* ----------------------------------------------------- LED / button --- */
void board_led_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;
    GPIOA->MODER &= ~(3UL << (5U * 2U));
    GPIOA->MODER |=  (1UL << (5U * 2U));                /* PA5 output */
    GPIOA->BSRR = (1UL << (5U + 16U));                  /* off */
}

void board_led_set(int on)
{
    GPIOA->BSRR = on ? (1UL << 5U) : (1UL << (5U + 16U));
}

void board_led_toggle(void)
{
    GPIOA->ODR ^= (1UL << 5U);
}

void board_button_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    (void)RCC->AHB1ENR;
    GPIOC->MODER &= ~(3UL << (13U * 2U));               /* PC13 input (board has its own pull-up) */
}

int board_button_pressed(void)
{
    return (GPIOC->IDR & (1UL << 13U)) == 0U;
}

/* ------------------------------------------------ Nextion screen link --- */
/* USART6: PC6 = TX (to the screen's RX), PC7 = RX (from the screen's TX).
 * Both pins use alternate function 8. USART6 sits on the APB2 bus, which also
 * runs at 16 MHz, so the baud divisor is the same as for the log: 139.
 *
 * Incoming bytes are caught by an interrupt and put in a small ring buffer,
 * so none are lost while the app is busy. port_hmi_getc() takes them out. */
#define HMI_RX_SIZE   128U                       /* must be a power of 2 */

static volatile uint8_t  hmi_rx_buf[HMI_RX_SIZE];
static volatile uint32_t hmi_rx_head;            /* written by the interrupt */
static volatile uint32_t hmi_rx_tail;            /* written by port_hmi_getc */

void USART6_IRQHandler(void)
{
    uint32_t sr = USART6->SR;

    if (sr & (USART_SR_RXNE | USART_SR_ORE))     /* reading DR clears both flags */
    {
        uint8_t c = (uint8_t)(USART6->DR & 0xFFU);
        uint32_t next = (hmi_rx_head + 1U) & (HMI_RX_SIZE - 1U);

        if (next != hmi_rx_tail)                 /* drop the byte only if the buffer is full */
        {
            hmi_rx_buf[hmi_rx_head] = c;
            hmi_rx_head = next;
        }
    }
}

void port_hmi_set_baud(uint32_t baud)
{
    /* divisor = clock / baud, rounded to the nearest whole number (16 MHz clock) */
    USART6->BRR = (PORT_CPU_HZ + (baud / 2U)) / baud;
}

void port_hmi_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
    (void)RCC->APB2ENR;

    GPIOC->MODER &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOC->MODER |=  ((2UL << (6U * 2U)) | (2UL << (7U * 2U)));   /* alternate function */
    GPIOC->AFR[0] &= ~((0xFUL << (6U * 4U)) | (0xFUL << (7U * 4U)));
    GPIOC->AFR[0] |=  ((8UL   << (6U * 4U)) | (8UL   << (7U * 4U)));  /* AF8 = USART6 */

    hmi_rx_head = 0;
    hmi_rx_tail = 0;

    port_hmi_set_baud(115200);
    USART6->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

    NVIC_SetPriority(USART6_IRQn, 3);
    NVIC_EnableIRQ(USART6_IRQn);
}

void port_hmi_putc(uint8_t c)
{
    while ((USART6->SR & USART_SR_TXE) == 0U)
    {
    }
    USART6->DR = c;
}

int port_hmi_getc(void)
{
    uint8_t c;

    if (hmi_rx_tail == hmi_rx_head)
    {
        return -1;                               /* nothing waiting */
    }
    c = hmi_rx_buf[hmi_rx_tail];
    hmi_rx_tail = (hmi_rx_tail + 1U) & (HMI_RX_SIZE - 1U);
    return (int)c;
}

/* ------------------------------------------------------- RAM figures --- */
extern char _ebss;                               /* end of data + bss, from the linker script */

uint32_t port_ram_used_bytes(void)
{
    return (uint32_t)(&_ebss) - (uint32_t)PORT_RAM_BASE;
}

uint32_t port_ram_total_bytes(void)
{
    return PORT_RAM_SIZE;
}

/* ------------------------------------------------------------ reset --- */
void port_reset(void)
{
    __DSB();
    NVIC_SystemReset();
    while (1) { }
}

/* ------------------------------------------------ receive-wire probe --- */
uint32_t port_hmi_probe(uint32_t wait_ms, uint32_t *shortest_low_ns, uint32_t *stuck_low)
{
    const uint32_t cyc_per_ms = PORT_CPU_HZ / 1000UL;
    uint32_t edges = 0;
    uint32_t shortest = 0xFFFFFFFFUL;
    uint32_t t_start, t_edge, now, level, prev;

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;

    *stuck_low = ((GPIOC->IDR & (1UL << 7U)) == 0U) ? 1U : 0U;

    __disable_irq();

    /* wait for the wire to go low (the screen starts a byte) */
    t_start = DWT->CYCCNT;
    while ((GPIOC->IDR & (1UL << 7U)) != 0U)
    {
        if ((DWT->CYCCNT - t_start) > (wait_ms * cyc_per_ms))
        {
            __enable_irq();
            *shortest_low_ns = 0;
            return 0;
        }
    }

    /* now time every pulse for 3 ms */
    prev   = 0;                                  /* we are low */
    t_start = DWT->CYCCNT;
    t_edge  = t_start;
    while (((now = DWT->CYCCNT) - t_start) < (3U * cyc_per_ms))
    {
        level = (GPIOC->IDR >> 7U) & 1U;
        if (level != prev)
        {
            if (prev == 0U)                      /* a low pulse just ended */
            {
                uint32_t width_cyc = now - t_edge;
                uint32_t width_ns  = width_cyc * (1000000000UL / PORT_CPU_HZ);   /* 62 ns per cycle */
                if (width_ns < shortest) { shortest = width_ns; }
            }
            t_edge = now;
            prev   = level;
            edges++;
        }
    }

    __enable_irq();
    *shortest_low_ns = (shortest == 0xFFFFFFFFUL) ? 0U : shortest;
    return edges;
}
