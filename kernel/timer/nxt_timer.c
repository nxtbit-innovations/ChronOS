/******************************************************************************
 * @file    nxt_timer.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   NxtCore-SRT software timer implementation.
 *
 * @details
 * Implements caller-owned one-shot and periodic timers over embedded timeout
 * objects. Expiry dispatches the callback and reloads periodic timers
 * relative to the current timeout tick when they remain running.
 *
 * @note
 * Timer operations use nested kernel critical sections through the timeout
 * subsystem. Read-only state queries do not enter critical sections.
 *
 * @warning
 * User callbacks execute synchronously during kernel tick processing with
 * maskable interrupts disabled. Callbacks must be bounded and must not block.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/


#include "nxt_timer.h"

#include "nxt_kernel.h"
#include "nxt_object.h"
#include "nxt_scheduler.h"
#include "nxt_timeout.h"
#include "nxt_api_section.h"
#include "nxt_trace_internal.h"
#include <string.h>


/**
 * @brief Validate timer pointer, object magic, and object type.
 * @param[in] timer Candidate timer object.
 * @retval true Pointer, magic, and type match a timer.
 * @retval false Any checked property is invalid.
 * @note Object deletion flags, timer mode/state, and timeout consistency are not
 * checked.
 */
static bool nxt_timer_validate (nxt_timer_t *timer ) {

    if(timer == NULL) {
        return false;
    }

    if(timer->obj_header.magic != NXT_OBJECT_MAGIC) {
        return false;
    }

    if(timer->obj_header.type != NXT_OBJECT_TIMER) {
        return false;
    }

    return true;
}

/**
 * @brief Complete timer expiry and optionally schedule the next period.
 * @param[in,out] timeout Expired embedded timeout whose owner should be a timer.
 * @note One-shot timers stop before callback dispatch. Periodic reload occurs
 * only when the callback has not stopped, deleted or explicitly rearmed the timer.
 */
NXT_SECTION_KERNEL
static void nxt_timer_timeout_callback (nxt_timeout_t *timeout ) {

    nxt_timer_t *timer;

    if(timeout == NULL) {
        return;
    }

    /*
     * Recover timer object.
     *
     * timeout.owner points back to timer object.
     */
    timer = (nxt_timer_t *)timeout->owner;
    if (timer == NULL) {
        return;
    }

    /* One-shot timers may be started again from their callback. */
    if (timer->mode != NXT_TIMER_PERIODIC) {
        timer->state = NXT_TIMER_STOPPED;
    }

    NXTRACE_EVENT_OBJECT(
        NXT_TRACE_EVENT_TIMER_EXPIRE,
        &timer->obj_header
    );

    /* Execute user callback */
    if(timer->callback != NULL) {

        NXTRACE_EVENT_OBJECT(
            NXT_TRACE_EVENT_TIMER_CALLBACK,
            &(timer->obj_header)
        );

        timer->callback(timer->argument);
    }

    /* Reload unless the callback stopped, deleted, or rearmed the timer. */
    if (timer->mode == NXT_TIMER_PERIODIC &&
        timer->state == NXT_TIMER_RUNNING &&
        timeout->state == NXT_TIMEOUT_EXPIRED) {

        nxt_timeout_insert ( &timer->timeout,
                            timer->period_tick);

        timer->state = NXT_TIMER_RUNNING;

        NXTRACE_EVENT_OBJECT(
            NXT_TRACE_EVENT_TIMER_START,
            &timer->obj_header
        );
    }

}


/*
 * ============================================================================
 * Initialize Timer
 * ============================================================================
 */
/* Initialize object metadata and callback fields, then register the timer. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_create (
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument ) {
    uint32_t irq_state = nxt_kernel_enter_critical();

    nxt_kernel_status_t status;

    if(timer == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_NULL_PTR;
    }

    if(callback == NULL) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    if(period_tick == 0U || period_tick > INT32_MAX) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    if (mode != NXT_TIMER_ONE_SHOT && mode != NXT_TIMER_PERIODIC) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* Initialize kernel object header */
    status = nxt_object_init (
        (nxt_object_header_t *)&timer->obj_header,
        NXT_OBJECT_TIMER,
        NXT_PRIV_KERNEL,
        NXT_PERM_NONE,
        NXT_OBJECT_FLAG_KERNEL |
        NXT_OBJECT_FLAG_STATIC
    );

    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    nxt_tcb_t *creator = nxt_scheduler_get_current();
    if (creator != NULL) {
        status = nxt_object_set_owner(&timer->obj_header, creator);
        if (status != NXT_KERNEL_OK) {
            nxt_kernel_exit_critical(irq_state);
            return status;
        }
    }

    /* Start from a detached timeout, including caller storage that was not zeroed. */
    memset(&timer->timeout, 0, sizeof(timer->timeout));
    nxt_timeout_object_init(&timer->timeout);
    timer->timeout.owner    = timer;
    timer->timeout.callback =  nxt_timer_timeout_callback;

    timer->mode        = mode;
    timer->state       = NXT_TIMER_STOPPED;
    timer->period_tick = period_tick;
    timer->callback    = callback;
    timer->argument    =  argument;

    status = nxt_object_register(&timer->obj_header);
    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*
 * ============================================================================
 * Delete Timer
 * ============================================================================
 */
/* Stop the timer before unregistering and poisoning its object header. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_delete(nxt_timer_t *timer)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status;

    if (!nxt_timer_validate(timer)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    status = __nxt_internal_timer_stop(timer);
    if (status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    timer->state = NXT_TIMER_STOPPED;

    status = nxt_object_destroy(&timer->obj_header);
    nxt_kernel_exit_critical(irq_state);
    return status;
}

/*
 * ============================================================================
 * Start Timer
 * ============================================================================
 */
/* Insert a stopped timer; an already-running timer is left unchanged. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_start (nxt_timer_t *timer) {

    uint32_t irq_state;

    if(!nxt_timer_validate(timer)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    irq_state = nxt_kernel_enter_critical();

    /* Already running */
    if(timer->state == NXT_TIMER_RUNNING) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_OK;
    }

    /* Insert into timeout subsystem */
    nxt_timeout_insert (
        &timer->timeout,
        timer->period_tick
    );

    timer->state = NXT_TIMER_RUNNING;

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}


/*
 * ============================================================================
 * Stop Timer
 * ============================================================================
 */
/* Remove only timers whose logical timer state is RUNNING. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_stop (nxt_timer_t *timer) {

    uint32_t irq_state;

    if(!nxt_timer_validate(timer)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    irq_state = nxt_kernel_enter_critical();

    if(timer->state == NXT_TIMER_RUNNING) {

        nxt_timeout_remove (&timer->timeout);

        timer->state = NXT_TIMER_STOPPED;
    }

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}


/*
 * ============================================================================
 * Restart Timer
 * ============================================================================
 */
/* Stop and then start so expiry is recalculated from the current tick. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_restart (nxt_timer_t *timer) {
    uint32_t irq_state = nxt_kernel_enter_critical();

    nxt_kernel_status_t status;

    if(!nxt_timer_validate(timer)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    status = __nxt_internal_timer_stop(timer);
    if(status != NXT_KERNEL_OK) {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    status = __nxt_internal_timer_start(timer);
    nxt_kernel_exit_critical(irq_state);
    return status;
}

/*
 * ============================================================================
 * Change Timer Period
 * ============================================================================
 */
/* Store the new period before conditionally restarting a running timer. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_change_period(nxt_timer_t *timer, uint32_t period_tick)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status;

    if (!nxt_timer_validate(timer)) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (period_tick == 0U || period_tick > INT32_MAX) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    timer->period_tick = period_tick;

    if (timer->state == NXT_TIMER_RUNNING)
    {
        status = __nxt_internal_timer_restart(timer);
        if (status != NXT_KERNEL_OK)
        {
            nxt_kernel_exit_critical(irq_state);
            return status;
        }
    }

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*
 * ============================================================================
 * Get Timer State
 * ============================================================================
 */
/* Map every invalid timer to the public STOPPED state. */
NXT_SECTION_KERNEL
nxt_timer_state_t __nxt_internal_timer_get_state(nxt_timer_t *timer)
{
    if (!nxt_timer_validate(timer)) {
        return NXT_TIMER_STOPPED;
    }

    return timer->state;
}

/*
 * ============================================================================
 * Get Remaining Time
 * ============================================================================
 */
/* Compare timeout expiry against the separate kernel tick counter. */
NXT_SECTION_KERNEL
uint32_t __nxt_internal_timer_get_remaining(nxt_timer_t *timer)
{
    uint32_t now;

    if (!nxt_timer_validate(timer)) {
        return 0U;
    }

    if (timer->state != NXT_TIMER_RUNNING) {
        return 0U;
    }

    now = nxt_kernel_get_tick();

    /* Timeout expiry tick is maintained by the timeout subsystem */
    if ((int32_t)(timer->timeout.expiry_tick - now) <= 0) {
        return 0U;
    }

    return timer->timeout.expiry_tick - now;
}

/*
 * ============================================================================
 * Timer running state
 * ============================================================================
 */
/* Report logical timer state rather than embedded timeout state/list linkage. */
bool __nxt_internal_timer_is_running (nxt_timer_t *timer) {

    if(!nxt_timer_validate(timer)) {
        return false;
    }

    return (timer->state == NXT_TIMER_RUNNING);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
