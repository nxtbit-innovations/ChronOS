/******************************************************************************
 * @file    nxt_task.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Static task and initial Cortex-M context construction.
 *
 * @details
 * Validates caller-owned storage, initializes task/object/wait metadata, fills
 * the stack pattern, constructs the hardware and software-saved register frame,
 * inserts the task into scheduling, and registers it globally.
 *
 * @note
 * Created tasks receive a ten-tick time slice and are initially exposed to the
 * scheduler before global object registration completes.
 *
 * @warning
 * Context words contain 32-bit pointer conversions and assume the ARM EABI,
 * Thumb execution, and the port's R4-R11 save/restore order. No rollback removes
 * a scheduler entry when subsequent object registration fails.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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

/** @brief Number of registers in the Cortex-M hardware exception frame. */
#define STACK_FRAME_SIZE         8
/** @brief Minimum accepted stack capacity in 32-bit words. */
#define NXT_TASK_MIN_STACK_WORDS 16
/** @brief Initial and reload round-robin quantum in scheduler ticks. */
#define NXT_DEFAULT_TIME_SLICE   10

/* =========================================================
 * STACK INITIALIZATION
 * ========================================================= */

/**
 * @brief Build the initial port-compatible task context.
 *
 * @param[in] stack_top One-past-end pointer for the task stack array.
 * @param[in] entry Task entry address written to the stacked PC.
 * @param[in] arg Task argument written to the stacked R0.
 * @return Saved stack pointer positioned below software-saved R4-R11.
 *
 * @note The one-past-end address is rounded down to eight-byte alignment before
 * sixteen words are pushed. LR is zero, so @p entry must not return.
 */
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
    *(--sp) = (uint32_t)__nxt_internal_task_exit; /* LR: task-exit trampoline */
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

/* Build the complete TCB and publish it to scheduler and object registry. */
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

    /* Clearing also initializes intrusive nodes and optional scheduling fields. */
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

    /* Fill before constructing the initial frame so used words become visible. */
    nxt_stack_init_pattern(stack_mem, stack_size_words);

    /* Initialize scheduler timing */
    tcb->time_quota = NXT_DEFAULT_TIME_SLICE;
    tcb->time_slice = tcb->time_quota;

    /* The saved SP is consumed directly by the architecture context switch. */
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

/**
 * @brief Task-exit trampoline invoked when a task entry function returns.
 *
 * Transfers control to the kernel termination path.
 *
 * @note This function must never return.
 * @warning The current task's stack must not be reclaimed until a context
 *          switch has completed.
 */
__attribute__((noreturn))
void __nxt_internal_task_exit(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    if (current != NULL) {
        nxt_scheduler_delete_task(current);
    }

    /*
     * The scheduler must switch away from this terminated task.
     * Reaching this loop indicates that the termination path has not
     * transferred control as expected.
     */
    // for (;;) {
    //     __WFI();
    // }
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
