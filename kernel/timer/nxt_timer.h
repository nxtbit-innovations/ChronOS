/******************************************************************************
 *
 * @file    nxt_timer.h
 *
 * @brief   NxtCore-SRT Software Timer API
 *
 * @details
 * This module provides software timers implemented using the kernel timeout
 * subsystem.
 *
 * Software timers do not maintain their own timer queue. All timing operations
 * are handled by nxt_timeout module.
 *
 * Features:
 *
 *  - Static allocation
 *  - One-shot timers
 *  - Periodic timers
 *  - Callback execution
 *  - Timeout subsystem integration
 *
 * Future:
 *
 *  - Timer service thread
 *  - Timer priority
 *  - Deferred callbacks
 *
 ******************************************************************************/

#ifndef NXT_TIMER_H
#define NXT_TIMER_H


#ifdef __cplusplus
extern "C" {
#endif



#include <stdint.h>
#include <stdbool.h>


#include "nxt_timeout.h"
#include "nxt_object.h"


/*
 * ============================================================================
 * Timer mode
 * ============================================================================
 */
typedef enum
{
    /* Timer executes callback once */
    NXT_TIMER_ONE_SHOT = 0,

    /* Timer automatically restarts after callback */
    NXT_TIMER_PERIODIC
} nxt_timer_mode_t;

/*
 * ============================================================================
 * Timer state
 * ============================================================================
 */
typedef enum
{
    /* Timer created but not running */
    NXT_TIMER_STOPPED = 0,

    /* Timer is active in timeout system */
    NXT_TIMER_RUNNING

} nxt_timer_state_t;

/*
 * ============================================================================
 * Timer callback
 * ============================================================================
 *
 * Callback is called when timer expires.
 *
 * Current implementation:
 *
 *      Executed from timeout processing context.
 *
 * Future:
 *
 *      Can be moved to timer service task.
 *
 */
typedef void (*nxt_timer_callback_t) ( void *argument);

/*
 * ============================================================================
 * Software timer object
 * ============================================================================
 *
 * Timer objects are statically allocated.
 *
 * Example:
 *
 *      static nxt_timer_t led_timer;
 *
 *
 */
typedef struct nxt_timer
{

    /*
     * ------------------------------------------------------------------------
     * Kernel object header
     * ------------------------------------------------------------------------
     */
    nxt_object_header_t obj_header;

    /*
     * ------------------------------------------------------------------------
     * Embedded timeout object
     * ------------------------------------------------------------------------
     */
    nxt_timeout_t timeout;

    /*
     * ------------------------------------------------------------------------
     * Timer mode
     * ------------------------------------------------------------------------
     */
    nxt_timer_mode_t mode;

    /*
     * ------------------------------------------------------------------------
     * Current state
     * ------------------------------------------------------------------------
     */
    nxt_timer_state_t state;

    /*
     * ------------------------------------------------------------------------
     * Timer period
     * ------------------------------------------------------------------------
     */
    uint32_t period_tick;

    /*
     * ------------------------------------------------------------------------
     * User callback
     * ------------------------------------------------------------------------
     */
    nxt_timer_callback_t callback;

    /*
     * ------------------------------------------------------------------------
     * Callback argument
     * ------------------------------------------------------------------------
     */
    void *argument;

} nxt_timer_t;


/*
 * ============================================================================
 * Timer initialization
 * ============================================================================
 *
 * Creates a software timer object.
 *
 * Timer starts in STOPPED state.
 *
 *
 * @param timer
 *      Timer object.
 *
 * @param mode
 *      One-shot or periodic.
 *
 * @param period_tick
 *      Expiry period in kernel ticks.
 *
 * @param callback
 *      Function executed after expiry.
 *
 * @param argument
 *      User callback argument.
 *
 */
nxt_kernel_status_t nxt_timer_init (
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument
);


/*
 * ============================================================================
 * Start timer
 * ============================================================================
 *
 * Inserts timer timeout into timeout scheduler.
 *
 */
nxt_kernel_status_t nxt_timer_start (nxt_timer_t *timer );


/*
 * ============================================================================
 * Stop timer
 * ============================================================================
 *
 * Removes timer from timeout scheduler.
 *
 */
nxt_kernel_status_t nxt_timer_stop (nxt_timer_t *timer );


/*
 * ============================================================================
 * Restart timer
 * ============================================================================
 *
 * Stops and starts timer again.
 *
 */
nxt_kernel_status_t nxt_timer_restart (nxt_timer_t *timer );


/*
 * ============================================================================
 * Check timer active state
 * ============================================================================
 */
bool nxt_timer_is_running (nxt_timer_t *timer );


#ifdef __cplusplus
}
#endif


#endif /* NXT_TIMER_H */