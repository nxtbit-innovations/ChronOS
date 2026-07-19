#ifndef NXT_SCHEDULER_POLICIES_H
#define NXT_SCHEDULER_POLICIES_H

#ifdef __cplusplus
extern "C" {
#endif

#include "nxt_tcb.h"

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

/*
 * ============================================================================
 * Scheduler Policy Types
 * ============================================================================
 */


/**
 * @brief Scheduler algorithm type.
 */
typedef enum
{

    /**
     * Fixed priority preemptive scheduling.
     * Highest priority READY task always runs.
     */
    NXT_SCHED_POLICY_FIXED_PRIORITY = 0,

    /**
     * Pure Round Robin.
     * Priority is ignored.
     */
    NXT_SCHED_POLICY_ROUND_ROBIN,

    /**
     * Priority based Round Robin. Highest priority queue wins.
     * Same priority tasks rotate.
     * default policy.
     */
    NXT_SCHED_POLICY_PRIORITY_RR,

    /**
     * Earliest Deadline First.
     * Task with earliest deadline executes.
     *
     * Future.
     *
     */
    NXT_SCHED_POLICY_EDF,

    /**
     * Rate Monotonic Scheduling.
     * Shorter period = higher priority.
     *
     * Future.
     *
     */
    NXT_SCHED_POLICY_RMS,

    /**
     * Priority aging scheduler.
     *
     * Waiting tasks gain priority
     * to prevent starvation.
     *
     * Future.
     *
     */
    NXT_SCHED_POLICY_AGING,

    /**
     * Fair scheduler.
     *
     * Similar concept to Linux CFS.
     *
     * Future.
     *
     */
    NXT_SCHED_POLICY_FAIR

} nxt_scheduler_policy_type_t;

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