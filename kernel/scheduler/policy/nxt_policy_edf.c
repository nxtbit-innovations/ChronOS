/******************************************************************************
 * @file    nxt_policy_edf.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Provisional earliest-deadline-first policy implementation.
 *
 * @details
 * When compiled in isolation for EDF, selection scans every READY list and
 * chooses the task with the earliest absolute_deadline using signed wrap-aware
 * subtraction. READY notification derives the absolute deadline from release
 * time and relative deadline, while the tick callback decrements the running
 * task's remaining budget.
 *
 * @note
 * The central policy dispatcher currently rejects EDF with a preprocessor
 * error, so this callback table cannot be selected in a normal build.
 *
 * @warning
 * This provisional policy performs no deadline-miss detection, job release,
 * budget enforcement, admission control, or immediate deadline preemption.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_tcb.h"


#if (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_EDF)

/* ============================================================================
 * Private Function Declarations
 * ============================================================================ */

static void nxt_policy_edf_init(void);

static nxt_tcb_t *nxt_policy_edf_select_next(void);

static void nxt_policy_edf_task_ready(nxt_tcb_t *task);

static void nxt_policy_edf_task_block(nxt_tcb_t *task);

static void nxt_policy_edf_task_remove(nxt_tcb_t *task);

static void nxt_policy_edf_tick(void);

static void nxt_policy_edf_time_slice_expired(void);

/* ============================================================================
 * Public Functions
 * ============================================================================ */

/*
 * Called when the scheduler starts.
 *
 * Future implementation may initialize:
 *
 *      • Deadline queues
 *      • Runtime statistics
 *      • Deadline monitoring
 *
 */

/** @brief Performs no initialization; EDF keeps no private data structure. */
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

/**
 * @brief Finds the READY task with the earliest absolute deadline.
 * @return Earliest-deadline task, or NULL when all READY queues are empty.
 * @note Equal deadlines retain the first task encountered by ascending priority
 * and list order.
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

/**
 * @brief Computes a task's absolute deadline on a READY notification.
 * @param[in,out] task Task to update, or NULL.
 * @note The addition is uint32_t wrapping arithmetic.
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

/**
 * @brief Accepts a BLOCKED notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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

/**
 * @brief Accepts a removal notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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

/**
 * @brief Decrements the current task's remaining execution budget.
 * @note NULL current tasks and zero budgets are left unchanged; reaching zero
 * does not block, signal, or reschedule the task.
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

/** @brief Ignores time-slice expiry; EDF does not rotate READY queues. */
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

/** @brief Provisional EDF callback table; dispatcher selection is disabled. */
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
