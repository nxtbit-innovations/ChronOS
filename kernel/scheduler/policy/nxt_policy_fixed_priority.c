/******************************************************************************
 * @file    nxt_policy_fixed_priority.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Fixed-priority scheduler policy implementation.
 *
 * @details
 * This policy selects the highest-priority ready task and keeps the scheduler
 * core responsible for queue management and task state transitions.
 *
 * The policy owns no private state and leaves all lifecycle notifications and
 * timing callbacks as no-ops. It always selects the head task at the highest
 * numeric READY priority and never rotates equal-priority tasks.
 *
 * @note This file emits code only when CONFIG_NXT_SCHEDULER_POLICY selects
 * NXT_SCHED_POLICY_FIXED_PRIORITY.
 *
 * @warning Equal-priority tasks behind the queue head do not run until earlier
 * tasks block, suspend, or are removed.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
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

/** @brief Performs no initialization because this policy has no private state. */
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

/**
 * @brief Selects the head of the highest-priority READY queue.
 * @return Selected task, or NULL when no READY task exists.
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

/**
 * @brief Accepts a READY notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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

/**
 * @brief Accepts a BLOCKED notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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

/**
 * @brief Accepts a removal notification without maintaining policy state.
 * @param[in] task Ignored task pointer.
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

/** @brief Performs no per-tick policy processing. */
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

/** @brief Ignores time-slice expiry; fixed priority does not rotate tasks. */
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

/** @brief Fixed-priority callback table selected by the policy dispatcher. */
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

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
