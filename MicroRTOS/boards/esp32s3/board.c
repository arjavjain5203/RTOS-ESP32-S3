#include "board.h"

#include <soc/interrupt_core0_reg.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/soc_caps.h>
#include <soc/system_reg.h>
#include <soc/systimer_reg.h>
#include <soc/uart_reg.h>

enum {
    /* ESP32-S3 SYSTIMER runs at XTAL / 2.5, giving 16 MHz on the 40 MHz board. */
    COUNTS_PER_TICK = 16000,
};

static void uart_write(char character)
{
    /* UART0's pins and baud are initialized by the SPI boot ROM. */
    while (((REG_READ(UART_STATUS_REG(0)) & UART_TXFIFO_CNT_M) >>
            UART_TXFIFO_CNT_S) >= SOC_UART_FIFO_LEN) {
    }
    REG_WRITE(UART_FIFO_REG(0), (unsigned char)character);
}

void board_write(const char *message)
{
    for (; *message != '\0'; ++message) {
        if (*message == '\n') {
            uart_write('\r');
        }
        uart_write(*message);
    }
}

void board_write_hex(uint32_t number)
{
    const char digits[] = "0123456789abcdef";
    for (int shift = 28; shift >= 0; shift -= 4) {
        uart_write(digits[(number >> shift) & 15]);
    }
}

void board_timer_start(void)
{
    REG_SET_BIT(SYSTEM_PERIP_CLK_EN0_REG, SYSTEM_SYSTIMER_CLK_EN);
    REG_SET_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_SYSTIMER_RST);
    REG_CLR_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_SYSTIMER_RST);
    REG_WRITE(SYSTIMER_CONF_REG, SYSTIMER_CLK_EN);
    REG_WRITE(SYSTIMER_TARGET0_CONF_REG, SYSTIMER_TARGET0_PERIOD_MODE | COUNTS_PER_TICK);
    REG_WRITE(SYSTIMER_COMP0_LOAD_REG, SYSTIMER_TIMER_COMP0_LOAD);
    REG_WRITE(SYSTIMER_INT_CLR_REG, SYSTIMER_TARGET0_INT_CLR);
    REG_WRITE(INTERRUPT_CORE0_SYSTIMER_TARGET0_INT_MAP_REG, BOARD_TIMER_INTERRUPT);
    REG_WRITE(SYSTIMER_INT_ENA_REG, SYSTIMER_TARGET0_INT_ENA);

    /* Start only the selected counter/comparator. Neither debug stall masks nor
       the reset-held CPU1 can gate this counter. */
    REG_WRITE(SYSTIMER_CONF_REG,
              SYSTIMER_CLK_EN | SYSTIMER_TIMER_UNIT0_WORK_EN | SYSTIMER_TARGET0_WORK_EN);
}

void board_timer_ack(void)
{
    REG_WRITE(SYSTIMER_INT_CLR_REG, SYSTIMER_TARGET0_INT_CLR);
    __asm__ volatile ("memw" ::: "memory");
}

static void finish_rom_boot(void)
{
    /* Release the ROM startup watchdog, matching a successful boot handoff. */
    REG_WRITE(RTC_CNTL_WDTWPROTECT_REG, UINT32_C(0x50d83aa1));
    REG_CLR_BIT(RTC_CNTL_WDTCONFIG0_REG, RTC_CNTL_WDT_EN);
    REG_WRITE(RTC_CNTL_WDTWPROTECT_REG, 0);
}

_Noreturn void board_fault(uint32_t cause, uint32_t pc, uintptr_t sp)
{
    board_write("\nFAULT cause=");
    board_write_hex(cause);
    board_write(" pc=");
    board_write_hex(pc);
    board_write(" sp=");
    board_write_hex(sp);
    board_write("\n");
    for (;;) {
        __asm__ volatile ("waiti 15" ::: "memory");
    }
}

void board_main(void)
{
    finish_rom_boot();
    board_write("Hello from MicroRTOS\n");
    board_timer_start();
    /* Verify the periodic peripheral in isolation before attempting preemption. */
    uint32_t count = 0;
    for (;;) {
        uint32_t pending;
        __asm__ volatile ("rsr %0, interrupt" : "=a"(pending));
        if (pending & (UINT32_C(1) << BOARD_TIMER_INTERRUPT)) {
            board_timer_ack();
            if (++count % 1000 == 0) {
                board_write("ticks=");
                board_write_hex(count);
                board_write("\n");
            }
        }
    }
}

void level3_interrupt(void)
{
    board_fault(UINT32_MAX, 0, 0);
}
