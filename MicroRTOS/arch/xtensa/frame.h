#ifndef MICRORTOS_XTENSA_FRAME_H
#define MICRORTOS_XTENSA_FRAME_H

#define FRAME_A0          0
#define FRAME_A1          4
#define FRAME_A2          8
#define FRAME_A3         12
#define FRAME_A4         16
#define FRAME_A5         20
#define FRAME_A6         24
#define FRAME_A7         28
#define FRAME_A8         32
#define FRAME_A9         36
#define FRAME_A10        40
#define FRAME_A11        44
#define FRAME_A12        48
#define FRAME_A13        52
#define FRAME_A14        56
#define FRAME_A15        60
#define FRAME_PC         64
#define FRAME_PS         68
#define FRAME_SAR        72
#define FRAME_LBEG       76
#define FRAME_LEND       80
#define FRAME_LCOUNT     84
#define FRAME_SCOMPARE1  88
#define FRAME_THREADPTR  92
#define FRAME_BR         96
#define FRAME_ACCLO     100
#define FRAME_ACCHI     104
#define FRAME_M0        108
#define FRAME_M1        112
#define FRAME_M2        116
#define FRAME_M3        120
#define FRAME_SIZE      128

#ifndef __ASSEMBLER__
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t a[16];
    uint32_t pc;
    uint32_t ps;
    uint32_t sar;
    uint32_t lbeg;
    uint32_t lend;
    uint32_t lcount;
    uint32_t scompare1;
    uint32_t threadptr;
    uint32_t br;
    uint32_t acclo;
    uint32_t acchi;
    uint32_t m[4];
    uint32_t reserved;
} XtensaFrame;

_Static_assert(offsetof(XtensaFrame, a[1]) == FRAME_A1, "stack pointer offset");
_Static_assert(offsetof(XtensaFrame, pc) == FRAME_PC, "program counter offset");
_Static_assert(offsetof(XtensaFrame, ps) == FRAME_PS, "processor status offset");
_Static_assert(offsetof(XtensaFrame, m[3]) == FRAME_M3, "MAC register offset");
_Static_assert(sizeof(XtensaFrame) == FRAME_SIZE && FRAME_SIZE % 16 == 0,
               "context frame must keep the call0 stack aligned");
#endif

#endif
