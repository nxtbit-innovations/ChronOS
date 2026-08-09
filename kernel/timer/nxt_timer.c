/******************************************************************************
 *
 * @file    nxt_timer.c
 *
 * @brief   NxtCore-SRT software timer implementation.
 *
 * @details
 *
 * Software timers are implemented on top of the kernel timeout subsystem.
 *
 * The timer module does NOT maintain its own timer list.
 *
 * Features:
 *
 *  - Static timer objects
 *  - One-shot timers
 *  - Periodic timers
 *  - Callback execution
 *
 *
 *****************************************************************************/


#include "nxt_timer.h"

#include "nxt_kernel.h"
#include "nxt_object.h"
#include "nxt_timeout.h"
#include "nxt_api_section.h"
#include "nxt_trace.h"


/*
 * ============================================================================
 * Timer validation
 * ============================================================================
 *
 * Validate timer object before kernel operation.
 *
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

/*
 * ============================================================================
 * Internal timeout callback
 * ============================================================================
 *
 * Called by timeout subsystem when timer expires.
 *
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

    /* Mark stopped first */
    timer->state = NXT_TIMER_STOPPED;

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

    /* Periodic timer reload */
    if(timer->mode == NXT_TIMER_PERIODIC) {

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
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_create (
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument ) {

    nxt_kernel_status_t status;

    if(timer == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if(callback == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    if(period_tick == 0) {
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
        return status;
    }

    /* Initialize timeout object */
    timer->timeout.owner    = timer;
    timer->timeout.callback =  nxt_timer_timeout_callback;

    timer->mode        = mode;
    timer->state       = NXT_TIMER_STOPPED;
    timer->period_tick = period_tick;
    timer->callback    = callback;
    timer->argument    =  argument;

    status = nxt_object_register(&timer->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    return NXT_KERNEL_OK;
}

/*
 * ============================================================================
 * Delete Timer
 * ============================================================================
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_delete(nxt_timer_t *timer)
{
    nxt_kernel_status_t status;

    if (!nxt_timer_validate(timer)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    status = __nxt_internal_timer_stop(timer);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    timer->state = NXT_TIMER_STOPPED;

    return nxt_object_destroy(&timer->obj_header);
}

/*
 * ============================================================================
 * Start Timer
 * ============================================================================
 */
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
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_restart (nxt_timer_t *timer) {

    nxt_kernel_status_t status;

    if(!nxt_timer_validate(timer)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    status = __nxt_internal_timer_stop(timer);
    if(status != NXT_KERNEL_OK) {
        return status;
    }

    return __nxt_internal_timer_start(timer);
}

/*
 * ============================================================================
 * Change Timer Period
 * ============================================================================
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_timer_change_period(nxt_timer_t *timer, uint32_t period_tick)
{
    nxt_kernel_status_t status;

    if (!nxt_timer_validate(timer)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (period_tick == 0U) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    timer->period_tick = period_tick;

    if (timer->state == NXT_TIMER_RUNNING)
    {
        status = __nxt_internal_timer_restart(timer);
        if (status != NXT_KERNEL_OK)
        {
            return status;
        }
    }

    return NXT_KERNEL_OK;
}

/*
 * ============================================================================
 * Get Timer State
 * ============================================================================
 */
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
bool __nxt_internal_timer_is_running (nxt_timer_t *timer) {

    if(!nxt_timer_validate(timer)) {
        return false;
    }

    return (timer->state == NXT_TIMER_RUNNING);
}
