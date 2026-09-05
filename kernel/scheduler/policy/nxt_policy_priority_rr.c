/******************************************************************************
 * @file    nxt_policy_priority_rr.c
 * @author  NxtCore-SRT
 * @brief   Priority round-robin scheduler policy implementation.
 *
 * @details
 * This policy selects the highest-priority ready task and rotates tasks within
 * the same priority level using round-robin time slicing.
 *
 * Responsibilities:
 *   - choose the next runnable task within the active priority band
 *   - provide policy lifecycle callbacks for task changes and ticks
 *   - rotate equal-priority tasks when the time slice expires
 *
 * Design notes:
 *   - ready queues remain under scheduler ownership
 *   - this policy uses the scheduler's RR helper functions for fairness
 ******************************************************************************/

#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_tcb.h"
#include "nxt_config_internal.h"


#if (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY_RR)

/* ============================================================================
 * Private Function Declarations
 * ============================================================================ */
static void nxt_policy_priority_rr_init(void);

static nxt_tcb_t * nxt_policy_priority_rr_select_next(void);

static void nxt_policy_priority_rr_task_ready(nxt_tcb_t *task);

static void nxt_policy_priority_rr_task_block(nxt_tcb_t *task);

static void nxt_policy_priority_rr_task_remove(nxt_tcb_t *task);

static void nxt_policy_priority_rr_tick(void);

static void nxt_policy_priority_rr_time_slice_expired(void);


/* ============================================================================
 * Public Functions
 * ============================================================================ */

/*
 * Called when scheduler starts.
 *
 * Priority RR does not require private data.
 * Ready queues are owned by scheduler core.
 */
static void nxt_policy_priority_rr_init(void) {
    /*
     * No initialization required.
     *
     * Future use:
     *
     *      - initialize RR cursors
     *      - initialize accounting
     *
     */
}


/*
 * ============================================================================
 * Select Next Task
 * ============================================================================
 *
 * Algorithm:
 *      1. Search highest READY priority.
 *      2. Select next task from that priority queue.
 *      3. Rotate tasks of same priority fairly.
 *
 * Example:
 * Priority 8:
 *      Task A
 *      Task B
 * Priority 2:
 *      Task C
 * Result: A B A B
 *
 * When Priority 8 blocks:
 *      C
 */
static nxt_tcb_t *nxt_policy_priority_rr_select_next(void)
{
    return nxt_scheduler_pick_priority_rr();

} 


/*
 * ============================================================================
 * Task READY notification
 * ============================================================================
 * Called when a task changes:
 *      BLOCKED -> READY
 *      SUSPENDED -> READY
 *      CREATED -> READY
 * The scheduler core already inserted the task
 * into the ready queue.
 *
 */
static void nxt_policy_priority_rr_task_ready(nxt_tcb_t *task) {
    /*
     * No policy-specific operation.
     *
     * Scheduler owns queues.
     */
    (void)task;

}


/*
 * ============================================================================
 * Task BLOCK notification
 * ============================================================================
 * Called when running task blocks.
 *
 * Examples:
 *      Delay
 *      Mutex wait
 *      Semaphore wait
 */
static void nxt_policy_priority_rr_task_block(nxt_tcb_t *task) {
    /*
     * No action required.
     *
     * Scheduler removes task
     * from ready queue.
     */
    (void)task;
}


/*
 * ============================================================================
 * Task REMOVE notification
 * ============================================================================
 * Called when task is deleted.
 *
 */
static void nxt_policy_priority_rr_task_remove(nxt_tcb_t *task) {
    /*
     * No policy state exists.
     */
    (void)task;

}


/*
 * ============================================================================
 * System Tick
 * ============================================================================
 * Called every system tick.
 *
 * Future:
 *      - CPU usage accounting
 *      - execution statistics
 */
static void nxt_policy_priority_rr_tick(void) {

}


/*
 * ============================================================================
 * Time Slice Expired
 * ============================================================================
 * Called when current task consumed its quantum.
 *
 * Example:
 * Before:
 *      READY Queue
 *      Task A -> Task B -> Task C
 * After:
 *      Task B -> Task C -> Task A
 * Only tasks with SAME priority rotate.
 *
 */
static void nxt_policy_priority_rr_time_slice_expired(void) {

    nxt_scheduler_rotate_current_priority();

}


/*
 * ============================================================================
 * Scheduler Policy Object
 * ============================================================================
 * This object is registered with the scheduler core.
 *
 */

const nxt_scheduler_policy_ops_t
nxt_policy_priority_rr =
{
    /* Initialization */
    .init = nxt_policy_priority_rr_init,

    /* Select next runnable task */
    .select_next = nxt_policy_priority_rr_select_next,

    /* Task events */
    .task_ready  = nxt_policy_priority_rr_task_ready,
    .task_block  = nxt_policy_priority_rr_task_block,
    .task_remove = nxt_policy_priority_rr_task_remove,

    /* Timing events */
    .tick               = nxt_policy_priority_rr_tick,
    .time_slice_expired = nxt_policy_priority_rr_time_slice_expired
};

#endif
