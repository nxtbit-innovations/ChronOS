#ifndef NXT_SCHEDULER_POLICIES_H
#define NXT_SCHEDULER_POLICIES_H

#ifdef __cplusplus
extern "C" {
#endif

#include "nxt_tcb.h"
#include "nxt_config.h"

/* =========================================================
 * NXT RTOS Scheduler Policies
 * =========================================================
 *
 * This module contains the scheduling algorithms used by
 * the scheduler core.
 *
 * The scheduler core is responsible for:
 *   - maintaining task state
 *   - maintaining ready/delay/suspend queues
 *   - triggering context switches
 *
 * The policy layer is responsible only for selecting the
 * next task to execute.
 *
 * Keeping the policy separate allows new scheduling
 * algorithms to be added without modifying the scheduler.
 *
 * Supported policies:
 *
 *   • Fixed Priority
 *   • Round Robin
 *   • Priority + Round Robin
 *
 * Future policies:
 *
 *   • Earliest Deadline First (EDF)
 *   • Rate Monotonic Scheduling (RMS)
 *   • Fair Scheduling
 *
 * =========================================================
 */


/* =========================================================
 * Scheduler Policy Types
 * ========================================================= */

/**
 * @brief Fixed Priority Scheduler.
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
 * @brief Pure Round Robin Scheduler.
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
 * @brief Priority Round Robin Scheduler.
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
 * @brief Earliest Deadline First Scheduler.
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
 * @brief Rate Monotonic Scheduler.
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
 * @brief Priority Aging Scheduler.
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


/**
 * @brief Fair Scheduler.
 *
 * Future implementation.
 *
 * Similar concept:
 *      - Linux Completely Fair Scheduler (CFS)
 * Behavior:
 *      - Tasks receive CPU time based on fairness accounting.
 *
 */
#define NXT_SCHED_POLICY_FAIR                    6U

/*
 * ============================================================================
 * Scheduler Policy Operations
 * ============================================================================
 *
 * Every scheduler algorithm implements this interface.
 *
 */

typedef struct
{
    /* Initialize scheduler policy. */
    void (*init)(void);

    /* Select next task to execute. Called by scheduler core. */
    nxt_tcb_t *(*select_next)(void);

    /* Task entered READY state. */
    void (*task_ready) (nxt_tcb_t *task);

    /* Task became blocked. */
    void (*task_block) (nxt_tcb_t *task);

    /* Task removed/deleted. */
    void (*task_remove) (nxt_tcb_t *task);

    /* Called every system tick. */
    void (*tick)(void);

    /* Time slice expired. */
    void (*time_slice_expired)(void);

} nxt_scheduler_policy_ops_t;

/*
 * ============================================================================
 * Active Scheduler Policy
 * ============================================================================
 *
 * Selected at build time or boot time.
 *
 */
extern const nxt_scheduler_policy_ops_t *nxt_active_scheduler_policy;

/* =========================================================
 * Scheduler Policy API
 * ========================================================= */

/**
 * @brief Initialize scheduler policy.
 */
void nxt_scheduler_policy_init(void);


/**
 * @brief Select next task.
 */
nxt_tcb_t *nxt_scheduler_policy_select_next(void);


/**
 * @brief Notify task READY.
 */
void nxt_scheduler_policy_task_ready(nxt_tcb_t *task);


/**
 * @brief Notify task BLOCKED.
 */
void nxt_scheduler_policy_task_block(nxt_tcb_t *task);


/**
 * @brief Notify task removed.
 */
void nxt_scheduler_policy_task_remove(nxt_tcb_t *task);


/**
 * @brief Scheduler tick event.
 */
void nxt_scheduler_policy_tick(void);


/**
 * @brief Time slice expired.
 */
void nxt_scheduler_policy_time_slice_expired(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_SCHEDULER_POLICIES_H */