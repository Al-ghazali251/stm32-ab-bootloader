/* Only boards that have a touch screen build this file: the build must define
 * APP_HMI_ENABLE (the Nucleo-F446RE makefile does). Everywhere else this file is empty,
 * so projects that link the whole core/app folder, like the Blue Pill's, still build. */
#ifdef APP_HMI_ENABLE

#include "app_hmi.h"
#include "app_boot.h"
#include "bl_bootinfo.h"
#include "bl_crc.h"
#include "bl_log.h"
#include "bl_slot.h"
#include "boot_info.h"
#include "flash_layout.h"
#include "slot_header.h"
#include "port.h"

#define HMI_REFRESH_MS   1000U
#define HMI_DIAG         0       /* 1 = every 5 s ask the screen for a test frame and time the wire */

static uint32_t last_refresh_ms;
static uint32_t renegotiate_after_ms;
static uint8_t  renegotiate_pending;
static uint32_t restart_count;
static uint32_t holdoff_until_ms;      /* ignore the zero-burst signature until this time */
#if HMI_DIAG
static uint32_t refresh_count;
#endif
static volatile uint8_t last_refresh_ms_request;

/* ------------------------------------------------------- low level ---- */

/* Every Nextion command ends with three 0xFF bytes */
static void send_end(void)
{
    port_hmi_putc(0xFF);
    port_hmi_putc(0xFF);
    port_hmi_putc(0xFF);
}

static void send_str(const char *s)
{
    while (*s != '\0')
    {
        port_hmi_putc((uint8_t)*s);
        s++;
    }
}

/* Write a number into buf as decimal text. Returns the new end of the text. */
static char *put_dec(char *buf, uint32_t v)
{
    char digits[10];
    int n = 0;

    if (v == 0U)
    {
        *buf++ = '0';
        return buf;
    }
    while (v > 0U)
    {
        digits[n++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (n > 0)
    {
        *buf++ = digits[--n];
    }
    return buf;
}

static char *put_str(char *buf, const char *s)
{
    while (*s != '\0')
    {
        *buf++ = *s++;
    }
    return buf;
}

/* bytes -> "3.9" (kilobytes with one decimal, rounded) */
static char *put_kb(char *buf, uint32_t bytes)
{
    uint32_t tenths = ((bytes * 10U) + 512U) / 1024U;

    buf = put_dec(buf, tenths / 10U);
    *buf++ = '.';
    *buf++ = (char)('0' + (tenths % 10U));
    return buf;
}

/* object.txt="text" */
static void set_text(const char *obj, const char *text)
{
    send_str(obj);
    send_str(".txt=\"");
    send_str(text);
    send_str("\"");
    send_end();
}

/* object.val=number */
static void set_val(const char *obj, uint32_t value)
{
    char num[12];
    char *end = put_dec(num, value);

    *end = '\0';
    send_str(obj);
    send_str(".val=");
    send_str(num);
    send_end();
}

/* ---------------------------------------------------- what to show ---- */

/* The header of a slot is good if its magic, version and header CRC are right.
 * (This is the quick check; the bootloader does the full check with the firmware CRC.) */
static const slot_header_t *good_header(uint32_t slot_addr)
{
    const slot_header_t *h = (const slot_header_t *)slot_addr;

    if (h->magic != SLOT_HDR_MAGIC || h->header_version != SLOT_HDR_VERSION)
    {
        return 0;
    }
    if (bl_crc32((const uint8_t *)h, SLOT_HDR_CRC_BYTES) != h->header_crc)
    {
        return 0;
    }
    if (h->fw_size == 0U || h->fw_size > SLOT_FW_MAX_SIZE)
    {
        return 0;
    }
    return h;
}

/* How many bytes of the bootloader area are really used: scan back from the end
 * of the area until a word is not erased (0xFFFFFFFF). */
static uint32_t bootloader_used(void)
{
    uint32_t words = BL_SIZE / 4U;
    const uint32_t *p = (const uint32_t *)0x08000000UL;

    while (words > 0U && p[words - 1U] == 0xFFFFFFFFUL)
    {
        words--;
    }
    return words * 4U;
}

/* "used / total KB" into the object, and the bar */
static void show_memory(const char *txt_obj, const char *bar_obj, uint32_t used, uint32_t total)
{
    char line[32];
    char *e = line;

    e = put_kb(e, used);
    e = put_str(e, " / ");
    e = put_kb(e, total);
    e = put_str(e, " KB");
    *e = '\0';

    set_text(txt_obj, line);
    set_val(bar_obj, (used >= total) ? 100U : (used * 100U) / total);
}

static void show_slot_version(const char *obj, uint32_t slot_addr)
{
    const slot_header_t *h = good_header(slot_addr);
    char line[16];
    char *e = line;

    if (h == 0)
    {
        e = put_str(e, "empty");
    }
    else
    {
        *e++ = 'v';
        e = put_dec(e, h->fw_version);
    }
    *e = '\0';
    set_text(obj, line);
}

/* A short message shown in the trial line for 4 seconds (for example a refusal) */
static uint32_t msg_until_ms;

static void show_message(const char *text)
{
    set_text("page0.tTrial", text);
    msg_until_ms = port_tick_ms() + 4000U;
}

static void refresh_screen(void)
{
    boot_info_t bi;
    char line[64];
    char *e;
    int mine = app_boot_my_slot();
    const char *letter = (mine == 0) ? "A" : (mine == 1) ? "B" : "?";
    const slot_header_t *ha = good_header(SLOT_A_ADDR);
    const slot_header_t *hb = good_header(SLOT_B_ADDR);
    int have_notebook = bootinfo_load(&bi);

    /* ---- page 0: status ---- */
    e = line;
    if (have_notebook && bi.state == BOOT_STATE_TRIAL)
    {
        e = put_str(e, "TRIAL ");
    }
    else
    {
        e = put_str(e, "CONFIRMED ");
    }
    e = put_str(e, letter);
    *e = '\0';
    set_text("page0.tState", line);

    show_slot_version("page0.tVerA", SLOT_A_ADDR);
    show_slot_version("page0.tVerB", SLOT_B_ADDR);

    e = line;
    e = put_str(e, "Running: ");
    e = put_str(e, letter);
    e = put_str(e, "   Trials left: ");
    if (have_notebook && bi.state == BOOT_STATE_TRIAL)
    {
        e = put_dec(e, bi.trials_left);
    }
    else
    {
        *e++ = '-';
    }
    *e = '\0';
    if ((int32_t)(port_tick_ms() - msg_until_ms) >= 0)      /* no message showing */
    {
        set_text("page0.tTrial", line);
    }

    set_val("page0.jProg", app_boot_progress_pct());

    /* ---- page 1: memory ---- */
    show_memory("page1.tBoot", "page1.jBoot", bootloader_used(), BL_SIZE);
    show_memory("page1.tSlA",  "page1.jSlA",  ha ? (SLOT_HEADER_SIZE + ha->fw_size) : 0U, SLOT_SIZE);
    show_memory("page1.tSlB",  "page1.jSlB",  hb ? (SLOT_HEADER_SIZE + hb->fw_size) : 0U, SLOT_SIZE);
    show_memory("page1.tRam",  "page1.jRam",  port_ram_used_bytes(), port_ram_total_bytes());
}


/* ---------------------------------------------------- button actions --- */
/* The screen sends:  AA <code> FF FF FF
 *   AA 01 = ARM    put the OTHER slot on trial, then restart
 *   AA 02 = SWITCH make the OTHER slot the confirmed one, then restart
 *   AA 03 = RESET  restart
 *   AA 10 / AA 11  page 0 / page 1 was just opened: refresh at once */

static uint32_t other_slot_of(uint32_t slot)
{
    return (slot == BOOT_SLOT_A) ? BOOT_SLOT_B : BOOT_SLOT_A;
}

static uint32_t slot_address(uint32_t slot)
{
    return (slot == BOOT_SLOT_A) ? SLOT_A_ADDR : SLOT_B_ADDR;
}

static void restart_now(const char *why)
{
    log_str(why);
    log_flush();
    port_delay_ms(50);
    port_reset();
}

/* Shared by ARM and SWITCH. Returns 0 if the notebook was changed (then we restart). */
static void change_slot(int arm_trial)
{
    boot_info_t bi;
    uint32_t other;
    int err;

    bootinfo_load(&bi);

    if (bi.state == BOOT_STATE_TRIAL)
    {
        log_str("HMI: refused, the running slot is still on trial\n");
        show_message("Wait: slot still on trial");
        return;
    }

    other = other_slot_of(bi.boot_slot);

    port_wdt_feed();
    err = slot_verify(slot_address(other));             /* the same 6-step check as the bootloader */
    port_wdt_feed();

    if (err != 0)
    {
        char line[40];
        char *e = line;

        log_str("HMI: refused, other slot failed verify, code ");
        log_dec((uint32_t)err);
        log_str("\n");

        e = put_str(e, "Slot ");
        e = put_str(e, (other == BOOT_SLOT_A) ? "A" : "B");
        e = put_str(e, " is bad (code ");
        e = put_dec(e, (uint32_t)err);
        e = put_str(e, ")");
        *e = '\0';
        show_message(line);
        return;
    }

    bi.boot_slot = other;
    if (arm_trial)
    {
        bi.state       = BOOT_STATE_TRIAL;
        bi.trials_left = BOOT_TRIALS_DEFAULT;
    }
    else
    {
        bi.state       = BOOT_STATE_CONFIRMED;
        bi.trials_left = 0U;
    }

    if (bootinfo_save(&bi) != 0)
    {
        log_str("HMI: refused, could not save the boot info\n");
        show_message("Flash write failed");
        return;
    }

    set_text("page0.tState", arm_trial ? "ARMED" : "SWITCHING");
    restart_now(arm_trial ? "HMI: trial armed, restarting\n" : "HMI: switched slot, restarting\n");
}

static void handle_command(uint8_t code)
{
    switch (code)
    {
    case 0x01:
        log_str("HMI: ARM pressed\n");
        change_slot(1);
        break;
    case 0x02:
        log_str("HMI: SWITCH pressed\n");
        change_slot(0);
        break;
    case 0x03:
        log_str("HMI: RESET pressed\n");
        set_text("page0.tState", "RESET");
        restart_now("HMI: restarting\n");
        break;
    case 0x7E:
        log_str("HMI: link test frame received OK (screen TX -> board RX works)\n");
        break;
    case 0x10:
    case 0x11:
        last_refresh_ms_request = 1;                    /* page opened: refresh now */
        break;
    default:
        break;
    }
}

/* Frame parser: wait for AA, then the code, then three FF. Anything else is dropped. */
static uint8_t  fr_state;       /* 0 = wait AA, 1 = code, 2..4 = FF number 1..3 */
static uint8_t  fr_code;

static void parse_byte(uint8_t b)
{
    switch (fr_state)
    {
    case 0:
        if (b == 0xAAU) { fr_state = 1; }
        break;
    case 1:
        fr_code  = b;
        fr_state = 2;
        break;
    case 2:
    case 3:
        fr_state = (b == 0xFFU) ? (uint8_t)(fr_state + 1U) : 0U;
        break;
    case 4:
        fr_state = 0;
        if (b == 0xFFU)
        {
            handle_command(fr_code);
        }
        break;
    default:
        fr_state = 0;
        break;
    }
}

/* ------------------------------------------------------ input log ----- */
/* Collect incoming bytes and print them as ONE line when the screen goes quiet
 * for 20 ms, for example:  HMI rx: AA 01 FF FF FF */
#define RX_LINE_MAX   24U

static uint8_t  rx_buf[RX_LINE_MAX];
static uint32_t rx_count;
static uint32_t rx_last_ms;
static uint32_t rx_first_ms;

static void log_byte(uint8_t b)
{
    const char *hex = "0123456789ABCDEF";

    port_log_putc(hex[b >> 4]);
    port_log_putc(hex[b & 0xFU]);
    port_log_putc(' ');
}

static void rx_flush(void)
{
    uint32_t zeros = 0;

    if (rx_count == 0U)
    {
        return;
    }

    /* A run of 6 or more 0x00 bytes is how a 9600-baud byte looks at 115200:
     * the screen has restarted (or fallen back to 9600) and needs its speed set again. */
    while (zeros < rx_count && rx_buf[zeros] == 0U)
    {
        zeros++;
    }
    if (zeros >= 6U && !renegotiate_pending &&
        (int32_t)(port_tick_ms() - holdoff_until_ms) >= 0)
    {
        renegotiate_pending  = 1;
        renegotiate_after_ms = port_tick_ms() + 300U;     /* let the screen finish talking */
    }
    log_str("[");
    log_dec(rx_first_ms);
    log_str(" ms] HMI rx: ");
    for (uint32_t i = 0; i < rx_count; i++)
    {
        log_byte(rx_buf[i]);
    }
    log_str("\n");
    rx_count = 0;
}

/* ------------------------------------------------------- public ------ */

/* A Nextion screen with the default Program.s talks at 9600 after every power-up or
 * restart. Say "baud=115200" at 9600 (this changes the speed only until the next power-off
 * and writes nothing to the screen's flash), wait, then continue at 115200. A screen that
 * is already at 115200 just ignores the 9600 bytes. With the recommended Program.s
 * (bauds=115200 first) the screen is already at 115200 and this changes nothing. */
static void negotiate(void)
{
    port_hmi_set_baud(9600);
    send_end();
    send_str("baud=115200");
    send_end();
    port_delay_ms(200);
    port_hmi_set_baud(115200);
    port_delay_ms(100);

    send_end();                         /* clears any half-received command in the screen */
    send_str("bkcmd=0");                /* the screen must not answer every command */
    send_end();
}

void hmi_init(void)
{
    port_hmi_init();                    /* starts at 115200 */
    negotiate();
    last_refresh_ms = port_tick_ms() - HMI_REFRESH_MS;   /* refresh at the first call */
    log_str("HMI: started\n");
}

void hmi_task(void)
{
    int c;

    while ((c = port_hmi_getc()) >= 0)
    {
        if (rx_count == 0U)
        {
            rx_first_ms = port_tick_ms();
        }
        if (rx_count < RX_LINE_MAX)
        {
            rx_buf[rx_count++] = (uint8_t)c;
        }
        parse_byte((uint8_t)c);
        rx_last_ms = port_tick_ms();
    }
    if (rx_count > 0U && (uint32_t)(port_tick_ms() - rx_last_ms) >= 20U)
    {
        rx_flush();
    }

    if (renegotiate_pending && (int32_t)(port_tick_ms() - renegotiate_after_ms) >= 0)
    {
        renegotiate_pending = 0;
        restart_count++;
        log_str("HMI: screen restarted? (count ");
        log_dec(restart_count);
        log_str("), sending the speed setup again\n");
        negotiate();
        holdoff_until_ms = port_tick_ms() + 3000U;     /* at most one attempt every 3 s */
        while (port_hmi_getc() >= 0) { }               /* throw away what arrived at the wrong speed */
        rx_count = 0;
        last_refresh_ms_request = 1;                   /* redraw everything now */
    }

    if (last_refresh_ms_request || (uint32_t)(port_tick_ms() - last_refresh_ms) >= HMI_REFRESH_MS)
    {
        last_refresh_ms_request = 0;
        last_refresh_ms = port_tick_ms();
        refresh_screen();

        /* LINK TEST (diagnostic): every 5th refresh, make the screen send AA 7E FF FF FF
         * back to us. If the log shows it, the screen's TX wire and speed are right. */
#if HMI_DIAG
        if ((++refresh_count % 5U) == 0U)
        {
            uint32_t shortest_ns, stuck;
            uint32_t edges;

            send_str("printh AA 7E FF FF FF");
            send_end();

            edges = port_hmi_probe(30U, &shortest_ns, &stuck);
            log_str("HMI probe: wire at start ");
            log_str(stuck ? "LOW" : "high");
            log_str(", edges=");
            log_dec(edges);
            log_str(", shortest low pulse=");
            log_dec(shortest_ns / 1000U);
            log_str(" us   (115200 baud = 9 us, 57600 = 17 us, 9600 = 104 us)\n");
        }
#endif
    }
}

#endif /* APP_HMI_ENABLE */
