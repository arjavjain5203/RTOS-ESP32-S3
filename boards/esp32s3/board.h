#ifndef MICRORTOS_BOARD_H
#define MICRORTOS_BOARD_H

#include <stdbool.h>
#include <stdint.h>

enum {
    BOARD_TIMER_INTERRUPT = 23,
    BOARD_SWITCH_INTERRUPT = 29,
    BOARD_FAULT_STACK = 256,
};

void board_write(const char *message);
void board_write_hex(uint32_t number);
void board_timer_start(void);
void board_timer_ack(void);
_Noreturn void board_fault(uint32_t cause, uint32_t pc, uintptr_t sp);

#endif
