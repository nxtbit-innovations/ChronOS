/******************************************************************************
 * @file    nxt_scheduler_policy.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Selects the active scheduler policy at build time.
 *
 * @details
 * This source file binds the scheduler core to the configured scheduling
 * policy implementation and forwards task lifecycle events to the active
 * policy callback table.
 *
 * Exactly one supported policy operation table is bound to
 * nxt_active_scheduler_policy. Small forwarding functions check both the table
 * pointer and callback pointer so policies may omit operations.
 *
 * @note
 * When CONFIG_NXT_SCHEDULER_POLICY is absent, priority round robin is selected.
 *
 * @warning
 * EDF and RMS selections intentionally issue preprocessor errors. Pure round
 * robin declares nxt_policy_round_robin, for which this component supplies no
 * definition. Aging and unknown identifiers also fail preprocessing.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_scheduler_policy.h"

/* ============================================================================
 * Private Definitions
 * ========================================================================== */

/**
 * @brief Declares a policy operation table defined by a policy source file.
 * @param[in] name Policy table symbol.
 */
#define NXT_POLICY_DECLARE(name) \
    extern const nxt_scheduler_policy_ops_t name

/**
 * @brief Defines the active-policy pointer for one selected table.
 * @param[in] name Policy table symbol.
 */
#define NXT_POLICY_SELECT(name) \
    const nxt_scheduler_policy_ops_t *nxt_active_scheduler_policy = &(name)

/* ============================================================================
 * Private Variables
 * ========================================================================== */

/* ============================================================================
 * Private Function Declarations
 * ========================================================================== */

/* ============================================================================
 * Public Functions
 * ========================================================================== */

/** @brief Default policy used when no build configuration is supplied. */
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

#error "Scheduler policy EDF is not yet implemented."

// NXT_POLICY_DECLARE(nxt_policy_edf);
// NXT_POLICY_SELECT(nxt_policy_edf);

#elif (CONFIG_NXT_SCHEDULER_POLICY == NXT_SCHED_POLICY_RMS) 

#error "Scheduler policy RMS is not yet implemented."

// NXT_POLICY_DECLARE(nxt_policy_rms);
// NXT_POLICY_SELECT(nxt_policy_rms);

#else
#error "Unknown scheduler policy"
#endif

/* Invoke optional policy initialization. */
void nxt_scheduler_policy_init(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->init) {
        nxt_active_scheduler_policy->init();
    }
}

/* Return the optional selector result, or NULL without a selector. */
nxt_tcb_t *nxt_scheduler_policy_select_next(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->select_next)
    {
        return nxt_active_scheduler_policy->select_next();
    }

    return NULL;
}


/* Forward a READY transition without validating the task pointer. */
void nxt_scheduler_policy_task_ready(nxt_tcb_t *task) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->task_ready)
    {
        nxt_active_scheduler_policy->task_ready(task);
    }

}


/* Forward a BLOCKED transition without validating the task pointer. */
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
/* Forward task removal without validating the task pointer. */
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


/* Forward one kernel tick when the policy supplies a tick callback. */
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
/* Forward time-slice expiry when the policy supplies a callback. */
void nxt_scheduler_policy_time_slice_expired(void) {

    if(nxt_active_scheduler_policy &&
       nxt_active_scheduler_policy->time_slice_expired)
    {
        nxt_active_scheduler_policy->time_slice_expired();
    }

}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/

