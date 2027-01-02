/******************************************************************************
 * @file    nxt_task.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal task creation interface.
 *
 * @details
 * Declares the privileged task-construction routine used by the syscall layer
 * and kernel-owned idle-task setup. All TCB and stack memory is caller-owned.
 *
 * @note
 * Creation initializes object metadata, timeout state, stack fill, initial
 * Cortex-M context, scheduler membership, and object-registry membership.
 *
 * @warning
 * This is an internal kernel API and provides no synchronization. The caller
 * must invoke it from serialized kernel context after scheduler/object-system
 * initialization.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TASK_H
#define NXT_TASK_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_tcb.h"
#include "nxt_syscall.h"
#include "nxt_kernel_status.h"

/* =========================================================
 * Task API
 * ========================================================= */

/**
 * @brief Initialize, schedule, and register a statically allocated task.
 *
 * @param[out] tcb Caller-owned task control block, cleared during creation.
 * @param[in] entry Initial task function; it must not return.
 * @param[in] arg Argument placed in initial R0 for @p entry.
 * @param[in] name Optional null-terminated name copied into object metadata.
 * @param[in,out] stack_mem Caller-owned stack array.
 * @param[in] stack_size_words Stack capacity in 32-bit words; minimum 16.
 * @param[in] priority Scheduler priority below NXT_CONFIG_MAX_PRIORITY.
 * @param[in] privilege Privilege stored in the object header.
 * @param[in] permission Syscall capability bitmap stored in the object header.
 *
 * @retval NXT_KERNEL_OK Task is registered and READY.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer, size, or priority is invalid.
 * @return An error from object initialization, scheduler insertion, or object
 *         registration.
 *
 * @post On success, @p tcb and @p stack_mem remain owned by the caller but are
 * managed by the kernel for the task lifetime.
 * @warning An object-registration failure leaves the task in the scheduler;
 * rollback is not implemented. A minimally sized stack can underflow by one
 * word when its one-past-end address requires eight-byte alignment adjustment.
 */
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
);


/**
 * @brief Internal task-exit trampoline.
 *
 * Invoked when a task entry function returns.
 * Transfers control to the kernel task-termination path.
 *
 * @note This function must never return.
 * @warning The current task's stack must not be freed until
 *          execution has switched to another task.
 */
__attribute__((noreturn))
void __nxt_internal_task_exit(void);


#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
