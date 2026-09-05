/******************************************************************************
 * @file    nxt_policy_fixed_priority.c
 * @author  NxtCore-SRT
 * @brief   Fixed-priority scheduler policy implementation.
 *
 * @details
 * This policy selects the highest-priority ready task and keeps the scheduler
 * core responsible for queue management and task state transitions.
 *
 * Responsibilities:
 *   - select the runnable task from the highest ready priority
 *   - provide task lifecycle callbacks for the active policy
 *   - define the fixed-priority policy operation table
 *
 * Design notes:
 *   - fixed priority does not perform time-slice rotation
 *   - equal-priority tasks are handled by the scheduler queue ordering
 ******************************************************************************/

#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_tcb.h"

#if (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_FIXED_PRIORITY)

/* ============================================================================
 * Private Function Declarations
 * ============================================================================ */

static void nxt_policy_fixed_priority_init(void);

static nxt_tcb_t *nxt_policy_fixed_priority_select_next(void);

static void nxt_policy_fixed_priority_task_ready(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_task_block(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_task_remove(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_tick(void);

static void nxt_policy_fixed_priority_time_slice_expired(void);

/* ============================================================================
 * Public Functions
 * ============================================================================ */

/*
 * Called when the scheduler starts.
 *
 * Fixed Priority scheduling does not maintain any private state.
 *
 * Ready queues are managed entirely by the scheduler core.
 *
 */

static void nxt_policy_fixed_priority_init(void)
{
    /*
     * No initialization required.
     *
     * Future use:
     *
     *      - Runtime statistics
     *      - CPU accounting
     *      - Performance counters
     */
}

/*
 * ============================================================================
 * Select Next Task
 * ============================================================================
 * Algorithm:
 *
 *      1. Search the highest READY priority.
 *      2. Return the task at the head of that READY queue.
 *
 * Tasks are never rotated.
 *
 * Example:
 *      Priority 8
 *          Task A
 *      Priority 5
 *          Task B
 *      Result:
 *          Task A
 *
 */

static nxt_tcb_t *nxt_policy_fixed_priority_select_next(void)
{
    return nxt_scheduler_pick_highest_ready();
}

/*
 * ============================================================================
 * Task READY Notification
 * ============================================================================
 *
 * Called when a task changes:
 *
 *      BLOCKED   -> READY
 *      SUSPENDED -> READY
 *      CREATED   -> READY
 *
 * The scheduler core has already inserted the task into
 * the appropriate READY queue.
 *
 */

static void nxt_policy_fixed_priority_task_ready(nxt_tcb_t *task)
{
    /*
     * No policy-specific operation.
     *
     * Scheduler core owns READY queues.
     */

    (void)task;
}

/*
 * ============================================================================
 * Task BLOCK Notification
 * ============================================================================
 *
 * Called when the running task blocks.
 *
 * Examples:
 *
 *      Delay
 *      Mutex wait
 *      Semaphore wait
 *      Queue wait
 *
 */

static void nxt_policy_fixed_priority_task_block(nxt_tcb_t *task)
{
    /*
     * No policy-specific operation.
     *
     * Scheduler core removes the task
     * from the READY queue.
     */

    (void)task;
}

/*
 * ============================================================================
 * Task REMOVE Notification
 * ============================================================================
 *
 * Called when a task is deleted.
 *
 */

static void nxt_policy_fixed_priority_task_remove(nxt_tcb_t *task)
{
    /*
     * No policy state exists.
     */

    (void)task;
}

/*
 * ============================================================================
 * System Tick
 * ============================================================================
 *
 * Called every system tick.
 *
 * Fixed Priority scheduling does not require periodic processing.
 *
 * Future:
 *
 *      - CPU accounting
 *      - Runtime statistics
 *      - Profiling
 *
 */

static void nxt_policy_fixed_priority_tick(void)
{
}

/*
 * ============================================================================
 * Time Slice Expired
 * ============================================================================
 *
 * Fixed Priority scheduling does not use time slicing.
 *
 * Therefore this callback intentionally performs no action.
 *
 */

static void nxt_policy_fixed_priority_time_slice_expired(void)
{
    /*
     * No operation.
     */
}

/* ============================================================================
 * Private Functions
 * ============================================================================ */

/*
 * This object is registered with the scheduler core.
 */

const nxt_scheduler_policy_ops_t
nxt_policy_fixed_priority =
{
    /* Initialization */
    .init = nxt_policy_fixed_priority_init,

    /* Select next runnable task */
    .select_next = nxt_policy_fixed_priority_select_next,

    /* Task events */
    .task_ready  = nxt_policy_fixed_priority_task_ready,
    .task_block  = nxt_policy_fixed_priority_task_block,
    .task_remove = nxt_policy_fixed_priority_task_remove,

    /* Timing events */
    .tick               = nxt_policy_fixed_priority_tick,
    .time_slice_expired = nxt_policy_fixed_priority_time_slice_expired
};

#endif
