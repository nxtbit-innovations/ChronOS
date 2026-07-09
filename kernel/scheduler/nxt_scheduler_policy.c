#include "nxt_scheduler_policy.h"

#include "nxt_scheduler.h"
#include "nxt_config.h"
#include "nxt_list.h"

/* =========================================================
 * Scheduler Policy
 * =========================================================
 *
 * This file contains the scheduling algorithms used by the
 * scheduler core.
 *
 * The scheduler core remains independent of the scheduling
 * policy.
 *
 * =========================================================
 */


/* =========================================================
 * Priority Scheduler
 * ========================================================= */

static inline nxt_tcb_t *priority_scheduler(void)
{
    return nxt_scheduler_pick_highest_ready();
}


/* =========================================================
 * Round Robin Scheduler
 * ========================================================= */

static inline nxt_tcb_t *round_robin_scheduler(void)
{
    return nxt_scheduler_pick_round_robin();
}


/* =========================================================
 * Priority + Round Robin Scheduler
 * ========================================================= */

static inline nxt_tcb_t *priority_rr_scheduler(void)
{
    return nxt_scheduler_pick_priority_rr();
}


/* =========================================================
 * Select Next Task
 * ========================================================= */

nxt_tcb_t *nxt_scheduler_policy_select_next(void)
{
#ifdef NXT_CONFIG_SCHEDULER_POLICY

#if NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_ROUND_ROBIN
    return nxt_scheduler_pick_round_robin();

#elif NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY
    return nxt_scheduler_pick_highest_ready();

#elif NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY_RR
    return nxt_scheduler_pick_priority_rr();

#endif

#else

    return nxt_scheduler_pick_round_robin();
#endif
}


/* =========================================================
 * Time Slice Processing
 * ========================================================= */

void nxt_scheduler_policy_time_slice_expired(void)
{
#if NXT_CONFIG_ROUND_ROBIN

    nxt_scheduler_rotate_current_priority();

#endif
}