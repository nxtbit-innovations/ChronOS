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

typedef enum
{
    /**
     * Highest priority ready task always executes.
     * No time slicing.
     */
    NXT_SCHED_POLICY_PRIORITY = 0,

    /**
     * All tasks execute equally using Round Robin.
     * Task priorities are ignored.
     */
    NXT_SCHED_POLICY_ROUND_ROBIN,

    /**
     * Highest priority task executes first.
     * Tasks of equal priority share CPU using
     * Round Robin.
     */
    NXT_SCHED_POLICY_PRIORITY_RR

} nxt_scheduler_policy_t;


/* =========================================================
 * Scheduler Policy Interface
 * ========================================================= */

/**
 * @brief Select the next task to execute.
 *
 * This function is called by the scheduler whenever a
 * scheduling decision is required.
 *
 * @return Pointer to the selected task.
 */
nxt_tcb_t *nxt_scheduler_policy_select_next(void);


/**
 * @brief Called when the running task's time slice expires.
 *
 * Performs any policy-specific processing required after
 * a time slice has elapsed.
 */
void nxt_scheduler_policy_time_slice_expired(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_SCHEDULER_POLICIES_H */