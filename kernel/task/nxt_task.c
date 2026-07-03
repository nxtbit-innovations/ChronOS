#include "nxt_task.h"
#include <string.h>

/* =========================================================
 * ARM Cortex-M4 EXCEPTION STACK FRAME
 *
 * When exception returns, hardware pops:
 * R0, R1, R2, R3, R12, LR, PC, xPSR
 * ========================================================= */

#define STACK_FRAME_SIZE 8

/* =========================================================
 * STACK INITIALIZATION
 * ========================================================= */

uint32_t* nxt_task_init_stack(
    uint32_t *stack_top,
    void (*entry)(void *),
    void *arg
)
{
    uint32_t *sp = stack_top;

    /* -----------------------------------------------------
     * Align stack (8-byte alignment required by ARM EABI)
     * ----------------------------------------------------- */
    sp = (uint32_t *)((uint32_t)sp & ~0x7);

    /* -----------------------------------------------------
     * Simulated hardware stack frame
     * ----------------------------------------------------- */

    *(--sp) = 0x01000000;       /* xPSR (Thumb bit set) */
    *(--sp) = (uint32_t)entry;  /* PC */
    *(--sp) = 0x00000000;       /* LR (EXC_RETURN to thread PSP) */
    *(--sp) = 0x00000000;       /* R12 */
    *(--sp) = 0x00000000;       /* R3 */
    *(--sp) = 0x00000000;       /* R2 */
    *(--sp) = 0x00000000;       /* R1 */
    *(--sp) = (uint32_t)arg;    /* R0 */

    /* -----------------------------------------------------
     * Software-saved registers (R4-R11)
     * initialize to known pattern
     * ----------------------------------------------------- */
    for (int i = 0; i < 8; i++)
    {
        *(--sp) = 0x00000000;
    }

    return sp;
}

/* =========================================================
 * TASK CREATE
 * ========================================================= */

bool nxt_task_create(
    nxt_tcb_t *tcb,
    void (*entry)(void *),
    void *arg,
    uint32_t *stack_mem,
    uint32_t stack_size_words
)
{
    if (!tcb || !stack_mem)
        return false;

    uint32_t *stack_top = stack_mem + stack_size_words;

    tcb->stack_base = stack_mem;
    tcb->stack_size = stack_size_words;

    tcb->sp = nxt_task_init_stack(stack_top, entry, arg);

    tcb->state = NXT_TASK_READY;

    return true;
}
