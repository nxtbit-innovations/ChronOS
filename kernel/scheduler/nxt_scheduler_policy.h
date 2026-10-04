/******************************************************************************
 * @file    nxt_scheduler_policy.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Build-time scheduler policy identifiers and callback interface.
 *
 * @details
 * Defines the operation table used to decouple task selection from scheduler
 * list ownership. CONFIG_NXT_SCHEDULER_POLICY selects one global callback table
 * at build time; wrapper functions tolerate a NULL table or NULL callback.
 *
 * Fixed priority and priority round robin are the currently selectable policy
 * implementations. EDF and RMS source files contain provisional algorithms but
 * selection is intentionally rejected by the dispatcher. The pure round-robin
 * identifier references a policy object not implemented in this component.
 *
 * @note
 * Policy callbacks do not own READY-list insertion or removal; the scheduler
 * core performs those mutations before issuing lifecycle notifications.
 *
 * @warning
 * Selecting EDF, RMS, aging, an unknown value, or the currently missing pure
 * round-robin object prevents a successful build.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SCHEDULER_POLICY_H
#define NXT_SCHEDULER_POLICY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "nxt_tcb.h"
#include "nxt_config_internal.h"

/* ============================================================================
 * Public Macros
 * ========================================================================== */

/**
 * @brief Selects strict fixed-priority scheduling.
 *
 * Behavior:
 *      - Highest priority READY task always executes.
 *      - No automatic time slicing.
 * Characteristics:
 *      Advantages:
 *          - Deterministic
 *          - Very low overhead
 *          - Suitable for hard real-time systems
 *      Limitations:
 *          - Lower priority starvation possible
 */
#define NXT_SCHED_POLICY_FIXED_PRIORITY        0U

/**
 * @brief Selects the currently unavailable pure round-robin policy.
 *
 * Behavior:
 *      - All tasks share CPU equally.
 *      - Task priority is ignored.
 *      - Tasks rotate after time slice expiration.
 * Characteristics:
 *      Advantages:
 *          - Simple
 *          - Fair CPU distribution
 *      Limitations:
 *          - Cannot guarantee task importance
 */
#define NXT_SCHED_POLICY_ROUND_ROBIN           1U



/**
 * @brief Selects highest-priority scheduling with equal-priority rotation.
 *
 * Default NxtCore-SRT scheduler.
 *
 * Behavior:
 *      1. Highest priority READY queue is selected.
 *      2. Tasks with the same priority execute using
 *         Round Robin time slicing.
 * Characteristics:
 *      Advantages:
 *          - Good embedded RTOS default
 *          - Supports task priorities
 *          - Provides fairness among equal priority tasks
 *      Limitations:
 *          - Lower priority starvation possible
 */
#define NXT_SCHED_POLICY_PRIORITY_RR             2U



/**
 * @brief Identifies the provisional, build-disabled EDF policy.
 *
 * Future implementation.
 *
 * Behavior:
 *      - Task with nearest deadline executes first.
 * Intended for:
 *      - Hard real-time applications
 *      - Deadline based scheduling
 */
#define NXT_SCHED_POLICY_EDF                     3U



/**
 * @brief Identifies the provisional, build-disabled RMS policy.
 *
 * Future implementation.
 *
 * Behavior:
 *      - Task with shortest execution period receives
 *        highest priority.
 * Intended for:
 *      - Periodic real-time tasks
 */
#define NXT_SCHED_POLICY_RMS                     4U


/**
 * @brief Reserved identifier for an unimplemented priority-aging policy.
 *
 * Future implementation.
 *
 * Behavior:
 *      - Waiting tasks gradually increase priority.
 * Purpose:
 *      - Prevent starvation
 *      - Improve fairness
 */
#define NXT_SCHED_POLICY_AGING                   5U



/* ============================================================================
 * Public Types
 * ========================================================================== */

/**
 * @brief Callback table implemented by a scheduling policy.
 *
 * All callbacks are optional. Queue and task-state ownership remains in the
 * scheduler core.
 */
typedef struct
{
    void (*init)(void); /**< Initializes private policy state. */
    nxt_tcb_t *(*select_next)(void); /**< Returns the task selected to run. */
    void (*task_ready) (nxt_tcb_t *task); /**< Observes a READY transition. */
    void (*task_block) (nxt_tcb_t *task); /**< Observes a BLOCKED transition. */
    void (*task_remove) (nxt_tcb_t *task); /**< Observes task removal. */
    void (*tick)(void); /**< Processes one kernel tick. */
    void (*time_slice_expired)(void); /**< Handles current-quantum expiry. */

} nxt_scheduler_policy_ops_t;

/*
 * ============================================================================
 * Active Scheduler Policy
 * ============================================================================
 *
 * Selected at build time or boot time.
 *
 */
/**
 * @brief Callback table selected by CONFIG_NXT_SCHEDULER_POLICY.
 * @warning Treat the pointer and table as read-only scheduler configuration.
 */
extern const nxt_scheduler_policy_ops_t *nxt_active_scheduler_policy;

/* ============================================================================
 * Public API
 * ========================================================================== */

/**
 * @brief Invokes the active policy initialization callback when present.
 */
void nxt_scheduler_policy_init(void);


/**
 * @brief Requests the active policy's next runnable task.
 * @return Selected task, or NULL when no policy/callback/task is available.
 */
nxt_tcb_t *nxt_scheduler_policy_select_next(void);


/**
 * @brief Notifies the active policy that a task entered READY state.
 * @param[in] task Task supplied unchanged to the callback; may be NULL.
 */
void nxt_scheduler_policy_task_ready(nxt_tcb_t *task);


/**
 * @brief Notifies the active policy that a task entered BLOCKED state.
 * @param[in] task Task supplied unchanged to the callback; may be NULL.
 */
void nxt_scheduler_policy_task_block(nxt_tcb_t *task);


/**
 * @brief Notifies the active policy that a task is being removed.
 * @param[in] task Task supplied unchanged to the callback; may be NULL.
 */
void nxt_scheduler_policy_task_remove(nxt_tcb_t *task);


/**
 * @brief Invokes the active policy's per-tick callback when present.
 * @note Called from nxt_kernel_tick() while the kernel critical section is held.
 */
void nxt_scheduler_policy_tick(void);


/**
 * @brief Invokes the active policy's time-slice-expiry callback when present.
 */
void nxt_scheduler_policy_time_slice_expired(void);


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_SCHEDULER_POLICY_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
