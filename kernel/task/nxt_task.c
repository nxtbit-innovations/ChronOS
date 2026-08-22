#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_priority.h"
#include "nxt_config.h"
#include "nxt_object.h"
#include "nxt_stack.h"
#include <stdint.h>
#include <string.h>

/* =========================================================
 * ARM Cortex-M4 EXCEPTION STACK FRAME
 *
 * When exception returns, hardware pops:
 * R0, R1, R2, R3, R12, LR, PC, xPSR
 * ========================================================= */

#define STACK_FRAME_SIZE         8
#define NXT_TASK_MIN_STACK_WORDS 16
#define NXT_DEFAULT_TIME_SLICE   10

/* =========================================================
 * STACK INITIALIZATION
 * ========================================================= */

static uint32_t* nxt_task_init_stack(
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

nxt_kernel_status_t __nxt_internal_task_create(
    nxt_tcb_t *tcb,
    void     (*entry)(void *),
    void      *arg,
    uint8_t   *name,
    uint32_t  *stack_mem,
    uint32_t   stack_size_words,
    uint32_t   priority,
    uint32_t   privilege,
    uint32_t   permission
)
{
    nxt_kernel_status_t status;

    /*  Validate parameters */
    if (tcb == NULL || stack_mem == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (entry == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (stack_size_words < NXT_TASK_MIN_STACK_WORDS)
        return NXT_KERNEL_INVALID_PARAM;

    if (priority >= NXT_CONFIG_MAX_PRIORITY)
        return NXT_KERNEL_INVALID_PARAM;

    /* Clear TCB */
    memset(tcb, 0, sizeof(nxt_tcb_t));

    nxt_timeout_object_init(&tcb->timeout);
    tcb->wait_object = NULL;
    tcb->wait_result = NXT_KERNEL_OK;

    uint32_t *stack_top = stack_mem + stack_size_words;

    /* Initialize common kernel object header */
    status = nxt_object_init(
        (nxt_object_header_t*)&tcb->obj_header, 
        NXT_OBJECT_TASK, 
        privilege,
        permission,
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC
    );
    
    if (status != NXT_KERNEL_OK){
        return status;
    }

    /* Set object name */
    if (name != NULL){
        nxt_object_set_name((nxt_object_header_t*)&tcb->obj_header, name);
    }

    /* Assign ownership to the creating task when available.
     * Kernel-created or bootstrap tasks keep owner NULL and are treated as
     * privileged system objects.
     */
    {
        nxt_tcb_t *creator = nxt_scheduler_get_current();

        if (creator != NULL && privilege == NXT_PRIV_USER) {
            nxt_object_set_owner(&tcb->obj_header, creator);
        }
    }

    /* Initialize task properties */
    tcb->stack_base = stack_mem;
    tcb->stack_size = stack_size_words;
    tcb->priority   = priority;

    /* Initialize stack protection pattern */
    nxt_stack_init_pattern(stack_mem, stack_size_words);

    /* Initialize scheduler timing */
    tcb->time_quota = NXT_DEFAULT_TIME_SLICE;
    tcb->time_slice = tcb->time_quota;

    /* Build initial CPU context */
    tcb->sp = nxt_task_init_stack(stack_top, entry, arg);

    tcb->state = NXT_TASK_SUSPENDED;

    status = nxt_scheduler_add_task(tcb);
    if (status != NXT_KERNEL_OK)
        return status;

    /* Register task in global object registry. */
    status = nxt_object_register(&tcb->obj_header);
    if (status != NXT_KERNEL_OK)
    {
        /*
         * TODO:
         *
         * Remove the task from the scheduler here if the scheduler
         * provides a corresponding remove operation.
         */
        return status;
    }

    /* Task is now fully created and ready. */
    tcb->state = NXT_TASK_READY;

    return NXT_KERNEL_OK;
}
