#include "nxt_scheduler_policy.h"

/*
 * ============================================================================
 * Internal Macros
 * ============================================================================
 */
#define NXT_POLICY_DECLARE(name) \
    extern const nxt_scheduler_policy_ops_t name

#define NXT_POLICY_SELECT(name) \
    const nxt_scheduler_policy_ops_t *nxt_active_scheduler_policy = &(name)

/*
 * ============================================================================
 * External Policy Implementations
 * ============================================================================
 */

 /* Default scheduler policy */
#ifndef CONFIG_NXT_SCHEDULER_POLICY
#define CONFIG_NXT_SCHEDULER_POLICY NXT_SCHED_POLICY_PRIORITY_RR
#endif

#if (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_FIXED_PRIORITY)

NXT_POLICY_DECLARE(nxt_policy_fixed_priority);
NXT_POLICY_SELECT(nxt_policy_fixed_priority);

#elif (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY_RR)

NXT_POLICY_DECLARE(nxt_policy_priority_rr);
NXT_POLICY_SELECT(nxt_policy_priority_rr);

#elif (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_ROUND_ROBIN)

NXT_POLICY_DECLARE(nxt_policy_round_robin);
NXT_POLICY_SELECT(nxt_policy_round_robin);

#elif (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_EDF)

NXT_POLICY_DECLARE(nxt_policy_edf);
NXT_POLICY_SELECT(nxt_policy_edf);

#elif (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_RMS) 

NXT_POLICY_DECLARE(nxt_policy_rms);
NXT_POLICY_SELECT(nxt_policy_rms);

#else
#error "Unknown scheduler policy"
#endif

/*
 * ============================================================================
 * Policy Initialization
 * ============================================================================
 */
void nxt_scheduler_policy_init(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->init) {
        nxt_active_scheduler_policy->init();
    }
}

/*
 * ============================================================================
 * Select Next Task
 * ============================================================================
 */
nxt_tcb_t *nxt_scheduler_policy_select_next(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->select_next)
    {
        return nxt_active_scheduler_policy->select_next();
    }

    return NULL;
}


/*
 * ============================================================================
 * Task Ready Notification
 * ============================================================================
 */
void nxt_scheduler_policy_task_ready(nxt_tcb_t *task) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->task_ready)
    {
        nxt_active_scheduler_policy->task_ready(task);
    }

}


/*
 * ============================================================================
 * Task Block Notification
 * ============================================================================
 */
void nxt_scheduler_policy_task_block(nxt_tcb_t *task) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->task_block)
    {
        nxt_active_scheduler_policy->task_block(task);
    }
}


/*
 * ============================================================================
 * Task Remove Notification
 * ============================================================================
 */
void nxt_scheduler_policy_task_remove(nxt_tcb_t *task) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->task_remove)
    {
        nxt_active_scheduler_policy->task_remove(task);
    }

}


/*
 * ============================================================================
 * Tick
 * ============================================================================
 */


void nxt_scheduler_policy_tick(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->tick)
    {
        nxt_active_scheduler_policy->tick();
    }

}


/*
 * ============================================================================
 * Time Slice Expired
 * ============================================================================
 */
void nxt_scheduler_policy_time_slice_expired(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->time_slice_expired)
    {
        nxt_active_scheduler_policy->time_slice_expired();
    }

}

// /* =========================================================
//  * Scheduler Policy
//  * =========================================================
//  *
//  * This file contains the scheduling algorithms used by the
//  * scheduler core.
//  *
//  * The scheduler core remains independent of the scheduling
//  * policy.
//  *
//  * =========================================================
//  */


// /* =========================================================
//  * Priority Scheduler
//  * ========================================================= */

// static inline nxt_tcb_t *priority_scheduler(void)
// {
//     return nxt_scheduler_pick_highest_ready();
// }


// /* =========================================================
//  * Round Robin Scheduler
//  * ========================================================= */

// static inline nxt_tcb_t *round_robin_scheduler(void)
// {
//     return nxt_scheduler_pick_round_robin();
// }


// /* =========================================================
//  * Priority + Round Robin Scheduler
//  * ========================================================= */

// static inline nxt_tcb_t *priority_rr_scheduler(void)
// {
//     return nxt_scheduler_pick_priority_rr();
// }


// /* =========================================================
//  * Select Next Task
//  * ========================================================= */

// nxt_tcb_t *nxt_scheduler_policy_select_next(void)
// {
// #ifdef NXT_CONFIG_SCHEDULER_POLICY

// #if NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_ROUND_ROBIN
//     return nxt_scheduler_pick_round_robin();

// #elif NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY
//     return nxt_scheduler_pick_highest_ready();

// #elif NXT_CONFIG_SCHEDULER_POLICY == NXT_SCHED_POLICY_PRIORITY_RR
//     return nxt_scheduler_pick_priority_rr();

// #endif

// #else

//     return nxt_scheduler_pick_round_robin();
// #endif
// }


// /* =========================================================
//  * Time Slice Processing
//  * ========================================================= */

// void nxt_scheduler_policy_time_slice_expired(void)
// {
// #if NXT_CONFIG_ROUND_ROBIN

//     nxt_scheduler_rotate_current_priority();

// #endif
// }