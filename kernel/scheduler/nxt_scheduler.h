/******************************************************************************
 * @file    nxt_scheduler.h
 * @author  NxtCore-SRT
 * @brief   Scheduler interface and runtime control definitions.
 *
 * This header provides:
 *   - scheduler control block definitions
 *   - task queue management interfaces
 *   - scheduler lifecycle and state APIs
 *   - policy integration hooks
 *
 * Configuration:
 *   - NXT_CONFIG_MAX_PRIORITY
 *
 * Dependencies:
 *   - nxt_tcb.h
 *   - nxt_list.h
 *   - nxt_kernel_status.h
 *
 * Copyright:
 *   Copyright (c) 2026 NxtCore-SRT
 *
 * License:
 *   Project license
 ******************************************************************************/

#ifndef NXT_SCHEDULER_H
#define NXT_SCHEDULER_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel_status.h"
#include "nxt_tcb.h"
#include "nxt_list.h"
#include "nxt_config_internal.h"

/* ============================================================================
 * Configuration / Build Switches
 * ========================================================================== */

/**
 * @brief Maximum number of task priority levels.
 *
 * This value is normally supplied by nxt_config_internal.h.
 */
#ifndef NXT_CONFIG_MAX_PRIORITY
#define NXT_CONFIG_MAX_PRIORITY    32U
#endif

/**
 * @brief Maximum number of scheduler priority levels.
 */
#define NXT_MAX_PRIORITY           NXT_CONFIG_MAX_PRIORITY

/**
 * @brief Convert a list-node pointer to its containing structure.
 *
 * @param[in] ptr
 *     Pointer to the structure member.
 *
 * @param[in] type
 *     Type of the containing structure.
 *
 * @param[in] member
 *     Name of the list-node member.
 */
#define NXT_CONTAINER_OF(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

/* ============================================================================
 * Public Types
 * ========================================================================== */

/**
 * @brief Scheduler runtime state.
 */
typedef enum
{
    /**
     * @brief Scheduler resources have been initialized.
     */
    NXT_SCHEDULER_INITIALIZED = 0,

    /**
     * @brief Scheduler startup has been requested.
     */
    NXT_SCHEDULER_STARTED,

    /**
     * @brief Scheduler is actively scheduling tasks.
     */
    NXT_SCHEDULER_RUNNING,

    /**
     * @brief Scheduler has been stopped.
     */
    NXT_SCHEDULER_STOPPED,

} nxt_scheduler_state_t;

/* ============================================================================
 * Public Structures
 * ========================================================================== */

/**
 * @brief Scheduler control block.
 *
 * Contains the complete runtime state owned by the scheduler core.
 *
 * The scheduler control block is currently implemented as a single global
 * instance. Future SMP support can provide one control block per CPU.
 */
typedef struct
{
    /**
     * @brief Current scheduler state.
     */
    nxt_scheduler_state_t state;

    /**
     * @brief Currently running task.
     */
    nxt_tcb_t *current_tcb;

    /**
     * @brief Pending task selected for execution.
     */
    nxt_tcb_t *next_tcb;

    /**
     * @brief Kernel idle task.
     */
    nxt_tcb_t *idle_tcb;

    /**
     * @brief Bitmap indicating priorities containing READY tasks.
     */
    uint32_t ready_bitmap;

    /**
     * @brief READY task queues indexed by priority.
     *
     * The queue order is significant for scheduling policies that use
     * round-robin execution.
     */
    nxt_list_t ready_list[NXT_MAX_PRIORITY];

    /**
     * @brief Tasks waiting for a scheduler delay to expire.
     */
    nxt_list_t delayed_list;

    /**
     * @brief Suspended tasks.
     */
    nxt_list_t suspended_list;

    /**
     * @brief Timeout entries associated with kernel objects.
     *
     * Object synchronization primitives may use this list for timed waits.
     */
    nxt_list_t timeout_list;

} nxt_scheduler_control_t;


/* ============================================================================
 * Public API
 * ========================================================================== */

/**
 * @brief Initialize the scheduler.
 *
 * Initializes scheduler resources, task queues, scheduler state,
 * and the configured scheduling policy.
 */
void
nxt_scheduler_init(void);


/**
 * @brief Start the scheduler.
 *
 * Selects the initial runnable task and starts scheduler execution.
 */
void
nxt_scheduler_start(void);


/**
 * @brief Perform a scheduler decision.
 *
 * Invokes the configured scheduling policy and requests an architecture-
 * specific context switch when the selected task differs from the current
 * task.
 */
void
nxt_scheduler_schedule(void);

/**
 * @brief Determine whether the scheduler is running.
 *
 * @return
 *     true if the scheduler is running.
 *
 * @return
 *     false otherwise.
 */
bool
nxt_scheduler_is_running(void);

/* ============================================================================
 * Public API (Task Management)
 * ========================================================================== */

/**
 * @brief Add a task to the scheduler.
 *
 * The task is inserted into the READY queue corresponding to its priority.
 *
 * @param[in] tcb
 *     Task control block.
 *
 * @return
 *     NXT_KERNEL_OK on success.
 *
 * @return
 *     NXT_KERNEL_INVALID_PARAM if tcb is NULL.
 */
nxt_kernel_status_t
nxt_scheduler_add_task(
    nxt_tcb_t *tcb
);


/**
 * @brief Remove a task from the scheduler.
 *
 * Removes the task from scheduler-owned queues and marks it deleted.
 *
 * Object-specific wait queues must be handled by their owning kernel object.
 *
 * @param[in] tcb
 *     Task control block.
 *
 * @return
 *     NXT_KERNEL_OK on success.
 *
 * @return
 *     NXT_KERNEL_INVALID_PARAM if tcb is NULL.
 */
nxt_kernel_status_t
nxt_scheduler_remove_task(
    nxt_tcb_t *tcb
);

void
nxt_scheduler_delete_task(
    nxt_tcb_t *tcb
);


/**
 * @brief Suspend a task.
 *
 * Moves the task to the scheduler suspended list.
 *
 * @param[in] tcb
 *     Task control block.
 */
nxt_kernel_status_t
nxt_scheduler_suspend_task(
    nxt_tcb_t *tcb
);


/**
 * @brief Resume a suspended task.
 *
 * Moves the task back to its priority READY queue.
 *
 * @param[in] tcb
 *     Task control block.
 */
nxt_kernel_status_t
nxt_scheduler_resume_task(
    nxt_tcb_t *tcb
);

/**
 * @brief Get the currently running task.
 *
 * @return
 *     Pointer to the current task control block.
 *
 * @retval NULL
 *     No task is currently running.
 */
nxt_tcb_t *
nxt_scheduler_get_current(void);



/* ============================================================================
 * Public API (Task State Management)
 * ========================================================================== */

/**
 * @brief Delay the currently running task.
 *
 * Removes the current task from its READY queue and places it in the
 * scheduler delayed list.
 *
 * @param[in] wake_ticks
 *     Absolute kernel tick at which the task becomes READY.
 */
void
nxt_scheduler_delay_current_task(
    uint32_t wake_ticks
);


/**
 * @brief Update delayed tasks.
 *
 * Moves expired delayed tasks back to their READY queues.
 *
 * @param[in] cur_tick
 *     Current kernel tick.
 */
void
nxt_scheduler_update_delays(
    uint32_t cur_tick
);


/**
 * @brief Block the currently running task.
 *
 * Removes the current task from the READY queue and changes its state to
 * BLOCKED.
 *
 * Object-specific synchronization primitives are responsible for placing
 * the task into their own wait queues.
 */
void
nxt_scheduler_block_current(void);


/**
 * @brief Make a blocked task READY.
 *
 * Inserts the task into its priority READY queue.
 *
 * @param[in] task
 *     Task to make READY.
 */
void
nxt_scheduler_ready_task(
    nxt_tcb_t *task
);


/* ============================================================================
 * Public API (Ready Queue)
 * ========================================================================== */

/**
 * @brief Get the READY queue for a priority.
 *
 * @param[in] priority
 *     Priority whose READY queue is requested.
 *
 * @return
 *     Pointer to the READY queue.
 *
 * @retval NULL
 *     Priority is outside the configured range.
 */
nxt_list_t *
nxt_scheduler_get_ready_queue(
    uint32_t priority
);


/**
 * @brief Get the highest-priority READY task.
 *
 * This is a generic scheduler primitive and does not implement a scheduling
 * policy. Policy implementations may use this function when their selection
 * semantics require the highest-priority READY task.
 *
 * @return
 *     Pointer to the highest-priority READY task.
 *
 * @retval NULL
 *     No READY task exists.
 */
nxt_tcb_t *
nxt_scheduler_pick_highest_ready(void);


/**
 * @brief Select next task using round robin.
 *
 * @return Selected task.
 */
nxt_tcb_t *nxt_scheduler_pick_round_robin(void);


/**
 * @brief Select task using priority round robin.
 *
 * @return Selected task.
 */
nxt_tcb_t *nxt_scheduler_pick_priority_rr(void);


/* ============================================================================
 * Public API (Time Slice)
 * ========================================================================== */

/**
 * @brief Update the current task time slice.
 *
 * Decrements the current task's remaining time slice and notifies the
 * scheduling policy when the slice expires.
 */
void
nxt_scheduler_update_time_slice(void);


/**
 * @brief Check scheduler status.
 *
 * @return true if scheduler is running.
 */
bool nxt_scheduler_is_running(void);


/**
 * @brief Trigger context switch.
 *
 * Requests architecture specific switch.
 */
void nxt_trigger_context_switch(void);


/**
 * @brief Task yield.
 *
 * Yeild a task upon a request
 */
void nxt_task_yield(void);


/**
 * @brief Rotate current priority task
 *
 * Rotate a same priority task
 */
void nxt_scheduler_rotate_current_priority(void);


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_SCHEDULER_H */
