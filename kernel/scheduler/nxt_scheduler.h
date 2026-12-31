/******************************************************************************
 * @file    nxt_scheduler.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Scheduler state, ready-queue, and task-transition interface.
 *
 * @details
 * Defines the single-core scheduler control block and the internal kernel APIs
 * that maintain READY, delayed, and suspended task lists. Runnable selection is
 * delegated to the configured policy, while this module owns task-state changes
 * and publishes current/next TCB pointers to the Cortex-M context switch.
 *
 * Running tasks remain linked in their priority READY list. Higher numeric
 * priority values are selected before lower values. A 32-bit bitmap tracks
 * which priority lists contain runnable tasks.
 *
 * @note
 * Most state-transition helpers do not enter a critical section themselves.
 * Trusted kernel callers must invoke them from an already serialized context.
 *
 * @warning
 * NXT_CONFIG_MAX_PRIORITY must not exceed 32 because READY membership is stored
 * in a uint32_t bitmap. TCB priorities must be validated before queue access.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SCHEDULER_H
#define NXT_SCHEDULER_H

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "nxt_kernel_status.h"
#include "nxt_tcb.h"
#include "nxt_list.h"
#include "nxt_config_internal.h"

/*==============================================================================
 *                          PUBLIC DEFINITIONS
 *============================================================================*/

/**
 * @brief Maximum number of task priority levels.
 *
 * This value is normally supplied by nxt_config_internal.h.
 * @warning Values above 32 are incompatible with the READY bitmap.
 */
#ifndef NXT_CONFIG_MAX_PRIORITY
#define NXT_CONFIG_MAX_PRIORITY    32U
#endif

/**
 * @brief Number of scheduler priority queues and valid priority values.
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
 *
 * @return Pointer to the containing object.
 * @warning @p ptr must address @p member within an object of @p type.
 */
#define NXT_CONTAINER_OF(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

/*==============================================================================
 *                         PUBLIC ENUMERATIONS
 *============================================================================*/

/**
 * @brief Scheduler runtime state.
 */
typedef enum
{
    NXT_SCHEDULER_INITIALIZED = 0, /**< Queues and policy are initialized. */
    NXT_SCHEDULER_STARTED, /**< Reserved startup state; currently never assigned. */
    NXT_SCHEDULER_RUNNING, /**< Initial runnable task has been selected. */
    NXT_SCHEDULER_STOPPED, /**< Reserved stopped state; currently never assigned. */

} nxt_scheduler_state_t;

/*==============================================================================
 *                          PUBLIC STRUCTURES
 *============================================================================*/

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
    nxt_scheduler_state_t state; /**< Scheduler lifecycle state. */
    nxt_tcb_t *current_tcb; /**< Task treated as currently running. */
    nxt_tcb_t *next_tcb; /**< Reserved pending selection; normally NULL. */
    nxt_tcb_t *idle_tcb; /**< Idle-task fallback pointer; currently never assigned. */
    uint32_t ready_bitmap; /**< Bit p is set when READY list p is nonempty. */

    /**
     * @brief READY task queues indexed by priority.
     *
     * The queue order is significant for scheduling policies that use
     * round-robin execution.
     */
    nxt_list_t ready_list[NXT_MAX_PRIORITY]; /**< Per-priority runnable queues. */

    /**
     * @brief Tasks waiting for a scheduler delay to expire.
     */
    nxt_list_t delayed_list; /**< Tasks awaiting absolute wake ticks. */

    /**
     * @brief Suspended tasks.
     */
    nxt_list_t suspended_list; /**< Explicitly suspended tasks. */

    /**
     * @brief Timeout entries associated with kernel objects.
     *
     * Object synchronization primitives may use this list for timed waits.
     */
    nxt_list_t timeout_list; /**< Reserved scheduler timeout list; not initialized here. */

} nxt_scheduler_control_t;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/**
 * @brief Initialize the scheduler.
 *
 * @details Clears the global control block, initializes every READY list plus
 * the delayed and suspended lists, clears architecture-visible TCB pointers,
 * enters NXT_SCHEDULER_INITIALIZED, and initializes the selected policy.
 *
 * @note The reserved timeout_list member is left zeroed rather than explicitly
 * initialized. Calling this while tasks are registered discards all scheduler
 * linkage.
 */
void
nxt_scheduler_init(void);


/**
 * @brief Start the scheduler.
 *
 * @details Selects the initial runnable task, marks it RUNNING, publishes it as
 * both architecture-visible current and next task, starts its CPU accounting,
 * and changes the scheduler state to NXT_SCHEDULER_RUNNING.
 *
 * @note If the READY bitmap is empty, or selection and the unassigned idle
 * fallback both return NULL, this function returns without starting.
 */
void
nxt_scheduler_start(void);


/**
 * @brief Perform a scheduler decision.
 *
 * Invokes the configured scheduling policy and requests an architecture-
 * specific context switch when the selected task differs from the current
 * task.
 *
 * @details The decision and scheduler-state publication occur with interrupts
 * masked through the kernel critical-section API. The outgoing stack is checked
 * before PendSV is requested after leaving the critical section.
 *
 * @note No switch is requested when the policy returns NULL or reselects the
 * current task.
 */
void
nxt_scheduler_schedule(void);

/**
 * @brief Determine whether the scheduler is running.
 *
 * @retval true Scheduler state is NXT_SCHEDULER_RUNNING.
 * @retval false Scheduler is in any other state.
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
 * @retval NXT_KERNEL_OK Task was appended and the policy was notified.
 * @retval NXT_KERNEL_INVALID_PARAM @p tcb is NULL.
 * @pre tcb->priority must be less than NXT_MAX_PRIORITY and the task must not
 * already be linked in a READY queue.
 * @note Reloads time_slice from time_quota and emits a TASK_CREATE trace event.
 * @warning This function does not validate priority or synchronize access.
 */
nxt_kernel_status_t
nxt_scheduler_add_task(
    nxt_tcb_t *tcb
);


/**
 * @brief Remove a task from the scheduler.
 *
 * Removes the task from a scheduler-owned list according to its state and marks
 * it deleted. Removing the current RUNNING task invokes scheduling.
 *
 * @param[in] tcb
 *     Task control block.
 *
 * @retval NXT_KERNEL_OK Removal processing completed.
 * @retval NXT_KERNEL_INVALID_PARAM @p tcb is NULL.
 * @warning BLOCKED tasks are removed through delay_node even when blocked on an
 * object-specific wait list. The caller must first unlink all applicable object
 * and timeout nodes. Removing the current task also clears current_tcb before
 * scheduling, so the current implementation can publish NULL as the outgoing
 * architecture TCB.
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
 * @note NULL returns INVALID_PARAM. READY/RUNNING tasks leave their ready
 * queue; DELAYED tasks leave delay tracking. BLOCKED, SUSPENDED and DELETED
 * states are rejected. Suspending the current task requests scheduling.
 * @warning The caller must ensure the task is linked in the list implied by its
 * state and must serialize scheduler mutations.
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
 * @note NULL and non-suspended targets return an error. A resumed task joins
 * its READY queue and may preempt a lower-priority current task.
 */
nxt_kernel_status_t
nxt_scheduler_resume_task(
    nxt_tcb_t *tcb
);

/**
 * @brief Get the currently running task.
 *
 * @return Current task control block, or NULL before start or while current-task
 * removal is in progress.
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
 * @note NULL current tasks and tasks not in RUNNING state are ignored. On
 * success the task becomes DELAYED and scheduling is requested immediately.
 * @warning The caller must calculate @p wake_ticks using wrapping tick
 * arithmetic and invoke this from a serialized kernel context.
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
 * @details Expiry uses signed subtraction to tolerate uint32_t tick wrap for
 * intervals shorter than 2^31 ticks. Each expired task is unblocked in list
 * order; an individual wakeup can schedule immediately when it outranks the
 * current task.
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
 * @note NULL current tasks and non-RUNNING current tasks are ignored. The
 * policy is notified before scheduling is requested.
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
 * @note NULL is ignored. Publishes deferred completion, inserts the task in
 * READY and notifies the active policy. The caller removes prior wait linkage
 * and requests scheduling when required.
 * @warning The caller must remove the task from its wait/delay structure and
 * ensure it is not already READY before calling.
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
 * @return Mutable pointer to the scheduler-owned READY queue, or NULL when
 * @p priority is outside the configured range.
 * @warning Direct mutation can desynchronize ready_bitmap and task states.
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
 * @return Head task from the highest numeric READY priority, or NULL when no
 * READY task exists or its bitmap/list state is inconsistent.
 */
nxt_tcb_t *
nxt_scheduler_pick_highest_ready(void);


/**
 * @brief Selects the successor in the current task's priority queue.
 *
 * @details If no current task or no task at its priority is available, falls
 * back to nxt_scheduler_pick_highest_ready(). This helper does not provide
 * global priority-independent round robin and does not rotate list nodes.
 * @return Selected task, or NULL when no READY task exists.
 */
nxt_tcb_t *nxt_scheduler_pick_round_robin(void);


/**
 * @brief Selects a task using highest-priority round-robin ordering.
 *
 * @details Selects the head of the highest-priority ready queue. Yield and
 * time-slice expiry rotate the queue before requesting a switch.
 * @return Selected task, or NULL when no READY list contains a task.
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
 * @note A NULL current task or zero time_quota disables processing. Expiry
 * reloads time_slice, invokes the policy callback, and schedules.
 */
void
nxt_scheduler_update_time_slice(void);


/* Repeated declaration retained for source compatibility. */
bool nxt_scheduler_is_running(void);


/**
 * @brief Trigger context switch.
 *
 * Requests architecture specific switch.
 * @note Implemented by the selected architecture port, not this component.
 */
void nxt_trigger_context_switch(void);


/**
 * @brief Declares the task-yield helper.
 * @warning No implementation of this symbol exists in the current repository.
 */
void nxt_task_yield(void);


/**
 * @brief Moves the current task to its READY queue tail.
 *
 * @note Does nothing when no current task exists or the queue contains at most
 * one node. It changes queue order but does not itself schedule.
 * @warning The current task and its priority are assumed valid and linked.
 */
void nxt_scheduler_rotate_current_priority(void);


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_SCHEDULER_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
