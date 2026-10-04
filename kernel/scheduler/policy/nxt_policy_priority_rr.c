/******************************************************************************
 * @file    nxt_policy_priority_rr.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Priority round-robin scheduler policy implementation.
 *
 * @details
 * This policy selects the highest-priority ready task and rotates tasks within
 * the same priority level using round-robin time slicing.
 *
 * READY queues and task states remain owned by the scheduler core. Selection
 * scans from the highest numeric priority and chooses the current task's next
 * list node at the active priority. Time-slice expiry moves the current node to
 * its queue tail before requesting a new scheduling decision.
 *
 * @note This file emits code only when CONFIG_NXT_SCHEDULER_POLICY selects
 * NXT_SCHED_POLICY_PRIORITY_RR.
 *
 * @warning Because selection itself chooses the current task's successor, any
 * scheduling request can switch equal-priority tasks even before slice expiry.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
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
/** @brief Performs no initialization because this policy has no private state. */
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
/**
 * @brief Selects according to scheduler-core priority-RR queue ordering.
 * @return Selected task, or NULL when no READY task exists.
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
/**
 * @brief Accepts a READY notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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
/**
 * @brief Accepts a BLOCKED notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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
/**
 * @brief Accepts a removal notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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
/** @brief Performs no per-tick policy processing. */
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
/** @brief Rotates the current task to its priority queue tail. */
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

/** @brief Priority round-robin callback table selected by the dispatcher. */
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
