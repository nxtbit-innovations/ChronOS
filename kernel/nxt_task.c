#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_task.h"

#define INITIAL_XPSR  (0x01000000)

void nxt_task_create(nxt_tcb_t *tcb,
                     void (*task_func)(void),
                     uint32_t *stack,
                     uint32_t stack_size)
{
    /* Save stack info */
    tcb->stack_base = stack;
    tcb->stack_size = stack_size;
    tcb->state = NXT_TASK_READY;

    /* ----------------------------
     * Initialize stack frame
     * ---------------------------- */

    uint32_t *sp = stack + stack_size;

    /* 8-byte alignment required */
    sp = (uint32_t *)((uint32_t)(sp) & ~0x7);

    *(--sp) = INITIAL_XPSR;     // xPSR
    *(--sp) = (uint32_t)task_func; // PC
    *(--sp) = 0xFFFFFFFD;       // LR (return to thread mode using PSP)

    *(--sp) = 0x00000000;       // R12
    *(--sp) = 0x00000000;       // R3
    *(--sp) = 0x00000000;       // R2
    *(--sp) = 0x00000000;       // R1
    *(--sp) = 0x00000000;       // R0

    /* Software saved registers (R4-R11) */
    for (int i = 0; i < 8; i++)
    {
        *(--sp) = 0x00000000;
    }

    /* Store stack pointer in TCB */
    tcb->sp = sp;
}