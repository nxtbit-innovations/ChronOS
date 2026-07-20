/**
 * ============================================================================
 * @file    nxt_policy_fixed_priority.c
 * @brief   NxtCore-SRT Fixed Priority Scheduler Policy
 * ============================================================================
 *
 * This module implements the Fixed Priority scheduling algorithm.
 *
 * Scheduling behavior:
 * --------------------------------------------------------------------------
 * 1. Priority scheduling
 *      The highest priority READY task always executes.
 *
 *      Example:
 *
 *          Priority 8
 *          ----------
 *          Task A
 *
 *          Priority 5
 *          ----------
 *          Task B
 *
 *          Priority 2
 *          ----------
 *          Task C
 *
 *          CPU: A A A A A
 *
 * --------------------------------------------------------------------------
 * 2. Equal priority behavior
 *      Tasks with the SAME priority are NOT time sliced.
 *      The task at the head of the READY queue continues executing
 *      until it:
 *          • blocks
 *          • delays
 *          • suspends
 *          • deletes itself
 *          • is preempted by a higher priority task
 *
 *      Example:
 *          Priority 5
 *          ----------
 *          Task A
 *          Task B
 *
 *          CPU: A A A A A
 *      Task B executes only after Task A leaves the READY state.
 *
 * --------------------------------------------------------------------------
 * 3. Lower priority starvation behavior
 *
 *      This scheduler intentionally follows strict priority rules.
 *      Example:
 *          Priority 10:
 *              Task A (never blocks)
 *          Priority 1:
 *              Task B
 *      Result:
 *              Task B never runs.
 *      Solutions:
 *          - Priority Round Robin
 *          - Priority Aging
 *          - Fair Scheduler
 *          - Time Partitioning
 *
 * --------------------------------------------------------------------------
 * Design:
 *      Scheduler Core:
 *          - Maintains task states
 *          - Maintains ready queues
 *          - Handles context switching
 *
 *      Policy Layer:
 *          - Selects highest priority READY task
 *          - No queue rotation
 *          - No time slicing
 *
 * ============================================================================
 */

#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_tcb.h"

#if (NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_FIXED_PRIORITY)

/*
 * ============================================================================
 * Internal Functions
 * ============================================================================
 */

static void nxt_policy_fixed_priority_init(void);

static nxt_tcb_t *nxt_policy_fixed_priority_select_next(void);

static void nxt_policy_fixed_priority_task_ready(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_task_block(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_task_remove(nxt_tcb_t *task);

static void nxt_policy_fixed_priority_tick(void);

static void nxt_policy_fixed_priority_time_slice_expired(void);

/*
 * ============================================================================
 * Initialize
 * ============================================================================
 *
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

/*
 * ============================================================================
 * Scheduler Policy Object
 * ============================================================================
 *
 * This object is registered with the scheduler core.
 *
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
