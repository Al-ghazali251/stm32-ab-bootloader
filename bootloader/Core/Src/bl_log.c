#include "main.h"
#include "bl_log.h"

#if BL_LOG_ENABLE

void log_init(void)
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

static void log_char(char c)
{
    while ((USART1->SR & USART_SR_TXE) == 0U)    /* wait until the data register is free */
    {
    }
    USART1->DR = (uint8_t)c;
}

void log_str(const char *s)
{
    while (*s != '\0')
    {
        if (*s == '\n')
        {
            log_char('\r');                      /* terminals want CR + LF */
        }
        log_char(*s);
        s++;
    }
}

void log_dec(uint32_t v)
{
    char digits[10];
    int n = 0;

    if (v == 0U)
    {
        log_char('0');
        return;
    }

    while (v > 0U)                               /* collect digits, last one first */
    {
        digits[n] = (char)('0' + (v % 10U));
        n++;
        v /= 10U;
    }

    while (n > 0)                                /* print them in the right order */
    {
        n--;
        log_char(digits[n]);
    }
}

void log_hex(uint32_t v)
{
    log_char('0');
    log_char('x');

    for (int shift = 28; shift >= 0; shift -= 4)
    {
        uint32_t nibble = (v >> shift) & 0xFU;
        log_char((char)(nibble < 10U ? ('0' + nibble) : ('A' + (nibble - 10U))));
    }
}

void log_flush(void)
{
    while ((USART1->SR & USART_SR_TC) == 0U)     /* TC = transmission complete */
    {
    }
}

#endif /* BL_LOG_ENABLE */
