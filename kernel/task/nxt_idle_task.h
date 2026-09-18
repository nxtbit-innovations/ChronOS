/**
 * ============================================================================
 * @file    nxt_idle_task.h
 * @brief   NxtCore-SRT Internal Idle Task
 * ============================================================================
 *
 * The idle task is a kernel-owned background task that executes whenever no
 * other application task is ready to run.
 *
 * Responsibilities (current):
 *  - Keep the scheduler busy when no user task is runnable.
 *  - Feed CPU runtime statistics.
 *
 * Future responsibilities:
 *  - Low power entry (WFI)
 *  - Deferred task deletion
 *  - Deferred ISR processing
 *  - Background memory cleanup
 *  - Watchdog servicing
 *  - Background diagnostics
 *
 * NOTE:
 * This is NOT a user task.
 * The kernel creates it automatically during initialization.
 *
 * ============================================================================
 */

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
 * @brief Stack size of idle task (words).
 *
 * May be overridden from configuration.
 */
#ifndef NXT_IDLE_STACK_SIZE
#define NXT_IDLE_STACK_SIZE    256U
#endif

/**
 * @brief Idle task priority.
 *
 * Must always be the lowest priority.
 */
#ifndef NXT_IDLE_PRIORITY
#define NXT_IDLE_PRIORITY      3U
#endif

/*----------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/**
 * @brief Creates the kernel idle task.
 *
 * Called once from kernel initialization.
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
 * Called once every idle loop iteration.
 *
 * Users may override this weak function.
 */
void
nxt_idle_hook(void);

#ifdef __cplusplus
}
#endif

#endif /* NXT_IDLE_TASK_H */