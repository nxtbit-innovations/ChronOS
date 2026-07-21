/**
 * ============================================================================
 * @file    nxt_policy_edf.c
 * @brief   NxtCore-SRT Earliest Deadline First (EDF) Scheduler Policy
 * ============================================================================
 *
 * This module implements the framework for the Earliest Deadline First
 * scheduling algorithm.
 *
 * Scheduling behavior:
 * --------------------------------------------------------------------------
 * 1. Earliest Deadline First
 *
 *      The READY task with the earliest absolute deadline is selected
 *      for execution.
 *
 *      Example:
 *
 *          Task A  Deadline = 100 ms
 *          Task B  Deadline = 50 ms
 *          Task C  Deadline = 75 ms
 *
 *          CPU:
 *
 *              B -> C -> A
 *
 * --------------------------------------------------------------------------
 * 2. Dynamic Priorities
 *
 *      EDF does not use fixed priorities.
 *
 *      A task's scheduling priority changes continuously according to
 *      its absolute deadline.
 *
 * --------------------------------------------------------------------------
 * 3. Real-Time Scheduling
 *
 *      EDF is optimal for single-core preemptive scheduling when:
 *
 *          • Tasks are independent
 *          • Deadlines equal periods
 *          • CPU utilization <= 100%
 *
 * --------------------------------------------------------------------------
 * Future Enhancements
 *
 *      • Relative deadlines
 *      • Absolute deadlines
 *      • Periodic task support
 *      • Sporadic tasks
 *      • Execution budget tracking
 *      • Deadline miss detection
 *      • Overload handling
 *
 * --------------------------------------------------------------------------
 * Design:
 *
 *      Scheduler Core:
 *          - Maintains task states
 *          - Maintains READY queues
 *          - Handles context switching
 *
 *      Policy Layer:
 *          - Compares deadlines
 *          - Selects earliest deadline task
 *          - Updates scheduling metadata
 *
 * ============================================================================
 */

#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_tcb.h"

#if (NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_EDF)

/*
 * ============================================================================
 * Internal Functions
 * ============================================================================
 */

static void nxt_policy_edf_init(void);

static nxt_tcb_t *nxt_policy_edf_select_next(void);

static void nxt_policy_edf_task_ready(nxt_tcb_t *task);

static void nxt_policy_edf_task_block(nxt_tcb_t *task);

static void nxt_policy_edf_task_remove(nxt_tcb_t *task);

static void nxt_policy_edf_tick(void);

static void nxt_policy_edf_time_slice_expired(void);

/*
 * ============================================================================
 * Initialize
 * ============================================================================
 *
 * Called when the scheduler starts.
 *
 * Future implementation may initialize:
 *
 *      • Deadline queues
 *      • Runtime statistics
 *      • Deadline monitoring
 *
 */

static void nxt_policy_edf_init(void)
{
    /*
     * No initialization required.
     */
}

/*
 * ============================================================================
 * Select Next Task
 * ============================================================================
 *
 * Future Algorithm:
 *
 *      1. Scan all READY tasks.
 *      2. Compare absolute deadlines.
 *      3. Select the earliest deadline.
 *
 * Temporary implementation:
 *
 *      Uses highest READY task until EDF infrastructure
 *      is implemented.
 *
 */

static nxt_tcb_t *nxt_policy_edf_select_next(void)
{
  nxt_tcb_t *selected = NULL;

    for (uint32_t p = 0; p < NXT_MAX_PRIORITY; p++)
    {
        nxt_list_t *queue = nxt_scheduler_get_ready_queue(p);

        nxt_list_node_t *node = queue->head;

        while (node != NULL)
        {
            nxt_tcb_t *task =
                NXT_CONTAINER_OF(node,
                                 nxt_tcb_t,
                                 ready_node);

            if (selected == NULL)
            {
                selected = task;
            }
            else if ((int32_t)
                     (task->absolute_deadline -
                      selected->absolute_deadline) < 0)
            {
                selected = task;
            }

            node = node->next;
        }
    }

    return selected;
}

/*
 * ============================================================================
 * Task READY Notification
 * ============================================================================
 *
 * Called when a task enters the READY state.
 *
 * Future:
 *
 *      Insert task into deadline-ordered structure.
 *
 */

static void nxt_policy_edf_task_ready(nxt_tcb_t *task)
{
    if (task == NULL)
        return;

    task->absolute_deadline =
        task->release_time +
        task->relative_deadline;
}

/*
 * ============================================================================
 * Task BLOCK Notification
 * ============================================================================
 *
 * Called when a task blocks.
 *
 * Future:
 *
 *      Remove task from deadline scheduling structures.
 *
 */

static void nxt_policy_edf_task_block(nxt_tcb_t *task)
{
    (void)task;
}

/*
 * ============================================================================
 * Task REMOVE Notification
 * ============================================================================
 *
 * Called when a task is deleted.
 *
 * Future:
 *
 *      Remove deadline information.
 *
 */

static void nxt_policy_edf_task_remove(nxt_tcb_t *task)
{
    (void)task;
}

/*
 * ============================================================================
 * System Tick
 * ============================================================================
 *
 * Called every system tick.
 *
 * Future:
 *
 *      • Update deadlines
 *      • Detect missed deadlines
 *      • Update execution budget
 *      • Generate trace events
 *
 */

static void nxt_policy_edf_tick(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    if (current == NULL)
        return;

    if (current->remaining_budget > 0) {
        current->remaining_budget--;
    }
}

/*
 * ============================================================================
 * Time Slice Expired
 * ============================================================================
 *
 * EDF does not require traditional Round Robin scheduling.
 *
 * Future implementation may:
 *
 *      • Re-evaluate earliest deadline
 *      • Trigger immediate rescheduling
 *
 */

static void nxt_policy_edf_time_slice_expired(void)
{
    /*
     * No operation required.
     *
     * Future implementation may trigger a
     * deadline re-evaluation.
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
nxt_policy_edf =
{
    /* Initialization */
    .init = nxt_policy_edf_init,

    /* Select next runnable task */
    .select_next = nxt_policy_edf_select_next,

    /* Task events */
    .task_ready  = nxt_policy_edf_task_ready,
    .task_block  = nxt_policy_edf_task_block,
    .task_remove = nxt_policy_edf_task_remove,

    /* Timing events */
    .tick               = nxt_policy_edf_tick,
    .time_slice_expired = nxt_policy_edf_time_slice_expired
};

#endif
