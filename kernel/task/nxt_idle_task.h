/******************************************************************************
 * @file    nxt_idle_task.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal kernel idle-task interface.
 *
 * @details
 * Defines the statically allocated kernel task that remains runnable when no
 * application task is ready. Its loop updates idle CPU statistics, calls a
 * weak application hook, and optionally flushes tracing.
 *
 * @note
 * The kernel creates this privileged task during initialization. Low-power
 * wait, deferred cleanup, watchdog service, and similar background work are
 * not implemented by the current idle loop.
 *
 * @warning
 * An override of nxt_idle_hook() must return promptly and must not block the
 * idle task; the scheduler relies on this task remaining runnable.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_IDLE_TASK_H
#define NXT_IDLE_TASK_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "nxt_kernel.h"

/*----------------------------------------------------------------------------
 * Configuration
 *---------------------------------------------------------------------------*/

/**
 * @brief Idle-task stack capacity in 32-bit words.
 *
 * May be overridden from configuration.
 */
#ifndef NXT_IDLE_STACK_SIZE
#define NXT_IDLE_STACK_SIZE    256U
#endif

/**
 * @brief Idle-task scheduler priority.
 *
 * Higher numeric values have higher scheduling priority, so an override must
 * select the lowest configured value appropriate for the active policy.
 */
#ifndef NXT_IDLE_PRIORITY
#define NXT_IDLE_PRIORITY      0U
#endif

/*----------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/**
 * @brief Creates the kernel idle task.
 *
 * Uses component-owned TCB and stack storage, kernel privilege, and all syscall
 * permissions. Returns the task-create status to the scheduler.
 *
 * @pre The object system and scheduler must already be initialized.
 * @warning Call once during kernel initialization. Repeated calls reuse the
 * same intrusive nodes and static storage.
 */
nxt_kernel_status_t
nxt_idle_task_create(void);

/**
 * @brief Gets the TCB of the kernel idle task.
 *
 * Called once from scheduler initialization.
 */
nxt_tcb_t *
nxt_idle_task_get_tcb(void);

/**
 * @brief Optional user idle hook.
 *
 * Called once every idle-loop iteration from task context.
 *
 * Users may override this weak function.
 *
 * @warning The hook must return and should not perform blocking work. It may be
 * called continuously because the idle loop currently performs no WFI.
 */
void
nxt_idle_hook(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_IDLE_TASK_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
