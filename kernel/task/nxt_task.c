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
 * registers it globally, and then inserts it into scheduling.
 *
 * @note
 * Created tasks receive a ten-tick time slice and are registered before
 * publication to the scheduler.
 *
 * @warning
 * Context words contain 32-bit pointer conversions and assume the ARM EABI,
 * Thumb execution, and the port's R4-R11 save/restore order.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_priority.h"
#include "chronos_config.h"
#include "nxt_object.h"
#include "nxt_stack.h"
#include "nxt_kernel.h"
#include "nxt_panic.h"
#include "nxt_api_section.h"
#include "nxt_port.h"
#include "nxt_port_arch.h"
#include <stdint.h>
#include <string.h>

/** @brief Minimum accepted stack capacity in 32-bit words. */
#define NXT_TASK_MIN_STACK_WORDS \
    (NXT_PORT_INITIAL_CONTEXT_WORDS + 1U + \
     (NXT_PORT_STACK_ALIGNMENT / sizeof(uint32_t) - 1U))
/** @brief Initial and reload round-robin quantum in scheduler ticks. */
#define NXT_DEFAULT_TIME_SLICE   10

/* =========================================================
 * TASK CREATE
 * ========================================================= */

/* Build the complete TCB and publish it to scheduler and object registry. */
nxt_kernel_status_t __nxt_internal_task_create(
    nxt_tcb_t *tcb,
    void     (*entry)(void *),
    void      *arg,
    const uint8_t *name,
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

    uint32_t irq_state = nxt_kernel_enter_critical();
    if (tcb == nxt_scheduler_get_current() ||
        nxt_object_is_registered(&tcb->obj_header)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_TASK_ALREADY_EXISTS;
    }

    /* Clearing also initializes intrusive nodes and optional scheduling fields. */
    memset(tcb, 0, sizeof(nxt_tcb_t));

    nxt_timeout_object_init(&tcb->timeout);
    tcb->wait_object = NULL;
    tcb->wait_result = NXT_KERNEL_OK;

    /* Initialize common kernel object header */
    status = nxt_object_init(
        (nxt_object_header_t*)&tcb->obj_header,
        NXT_OBJECT_TASK,
        privilege,
        permission,
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC
    );

    if (status != NXT_KERNEL_OK){
        nxt_kernel_exit_critical(irq_state);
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
    tcb->sp = nxt_port_stack_init(
        stack_mem,
        stack_size_words,
        entry,
        arg,
        __nxt_internal_task_exit
    );

    /* Validate the initial processor context. */
    if (tcb->sp == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* Publish a registered task to the scheduler only after setup succeeds. */
    status = nxt_object_register(&tcb->obj_header);
    if (status == NXT_KERNEL_OK) {
        status = nxt_scheduler_add_task(tcb);
        if (status != NXT_KERNEL_OK) {
            (void)nxt_object_destroy(&tcb->obj_header);
        } else if (nxt_scheduler_get_current() != NULL) {
            nxt_scheduler_schedule();
        }
    }

    nxt_kernel_exit_critical(irq_state);
    return status;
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
NXT_NORETURN
void __nxt_internal_task_exit(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    uint32_t irq_state = nxt_kernel_enter_critical();
    if (current == NULL || current->mutexes_held != 0U) {
        NXT_KERNEL_PANIC(NXT_PANIC_SCHEDULER_ERROR, "Invalid task exit");
    }

    nxt_object_revoke_owner(current);
    nxt_scheduler_delete_task(current);
    (void)nxt_object_destroy(&current->obj_header);
    nxt_kernel_exit_critical(irq_state);

    /*
     * The scheduler must switch away from this terminated task.
     * Reaching this loop indicates that the termination path has not
     * transferred control as expected.
     */
    for (;;) {
        nxt_port_wfi();
    }
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
