/******************************************************************************
 * @file    nxt_timer.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal statically allocated software-timer interface.
 *
 * @details
 * Software timers embed nxt_timeout_t and use the shared timeout list rather
 * than maintaining a timer-specific queue. Timers are caller-owned, may be
 * one-shot or periodic, and execute callbacks synchronously on expiry.
 *
 * @note
 * There is no timer service task, priority, or deferred callback mechanism.
 *
 * @warning
 * Callbacks run during kernel tick processing with interrupts masked and must
 * not block. Timer creation does not initialize all embedded timeout fields, so
 * storage must be zero-initialized or its timeout initialized beforehand.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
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
/** @brief Software-timer reload mode. */
typedef enum
{
    NXT_TIMER_ONE_SHOT = 0, /**< Execute once and remain stopped. */
    NXT_TIMER_PERIODIC /**< Reinsert after each callback. */
} nxt_timer_mode_t;

/*
 * ============================================================================
 * Timer state
 * ============================================================================
 */
/** @brief Observable software-timer state. */
typedef enum
{
    NXT_TIMER_STOPPED = 0, /**< Created but not logically running. */
    NXT_TIMER_RUNNING /**< Logically scheduled for expiry. */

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
/**
 * @brief Trusted callback invoked when a software timer expires.
 * @param[in] argument Opaque value supplied during timer creation.
 * @warning Timer creation is kernel-task/bootstrap only because callbacks
 *          execute synchronously in privileged tick context.
 * @warning Executes synchronously from kernel tick context with interrupts
 * masked. It must not block or perform lengthy processing.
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
/** @brief Caller-owned software timer with embedded timeout registration. */
typedef struct nxt_timer
{

    /*
     * ------------------------------------------------------------------------
     * Kernel object header
     * ------------------------------------------------------------------------
     */
    nxt_object_header_t obj_header; /**< Kernel identity and registry metadata. */

    /*
     * ------------------------------------------------------------------------
     * Embedded timeout object
     * ------------------------------------------------------------------------
     */
    nxt_timeout_t timeout; /**< Shared timeout-list registration. */

    /*
     * ------------------------------------------------------------------------
     * Timer mode
     * ------------------------------------------------------------------------
     */
    nxt_timer_mode_t mode; /**< One-shot or periodic reload behavior. */

    /*
     * ------------------------------------------------------------------------
     * Current state
     * ------------------------------------------------------------------------
     */
    nxt_timer_state_t state; /**< Logical timer state. */

    /*
     * ------------------------------------------------------------------------
     * Timer period
     * ------------------------------------------------------------------------
     */
    uint32_t period_tick; /**< Nonzero relative period in kernel ticks. */

    /*
     * ------------------------------------------------------------------------
     * User callback
     * ------------------------------------------------------------------------
     */
    nxt_timer_callback_t callback; /**< Required synchronous expiry callback. */

    /*
     * ------------------------------------------------------------------------
     * Callback argument
     * ------------------------------------------------------------------------
     */
    void *argument; /**< Opaque callback argument. */

} nxt_timer_t;


/** @brief Packed parameters used by the syscall timer-create wrapper. */
typedef struct 
{
    nxt_timer_t         *timer; /**< Caller-owned timer object. */
    nxt_timer_mode_t     mode; /**< Requested reload mode. */
    uint32_t             period_tick; /**< Nonzero period in kernel ticks. */
    nxt_timer_callback_t callback; /**< Required expiry callback. */
    void                *argument; /**< Opaque callback argument. */
} nxt_timer_create_params_t;

/**
 * @brief Initialize and register a stopped software timer.
 *
 * @param[in,out] timer Caller-owned timer storage.
 * @param[in] mode Reload mode; values other than NXT_TIMER_PERIODIC behave as
 *                 one-shot because mode validity is not checked.
 * @param[in] period_tick Nonzero expiry period in kernel ticks.
 * @param[in] callback Required expiry callback.
 * @param[in] argument Opaque value forwarded to @p callback.
 *
 * @retval NXT_KERNEL_OK Timer registered in STOPPED state.
 * @retval NXT_KERNEL_NULL_PTR @p timer is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM Callback is NULL or period is zero.
 * @return An object initialization or registration error.
 *
 * @warning The embedded timeout's owner and callback are assigned, but its
 * node, expiry, and state are not initialized. Zero-initialize @p timer or call
 * nxt_timeout_object_init() on its timeout before creation.
 */
nxt_kernel_status_t __nxt_internal_timer_create (
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument
);

/**
 * @brief Stop, unregister, and invalidate a software timer.
 * @param[in,out] timer Initialized timer to delete.
 * @retval NXT_KERNEL_OK Timer stopped and object metadata destroyed.
 * @retval NXT_KERNEL_BAD_OBJECT Timer magic or type is invalid.
 * @return A stop or object-destruction error.
 * @note Callback, argument, mode, period, and timeout owner remain in storage.
 */
nxt_kernel_status_t __nxt_internal_timer_delete(nxt_timer_t *timer);

/**
 * @brief Schedule a stopped timer relative to the current timeout tick.
 * @param[in,out] timer Initialized timer to start.
 * @retval NXT_KERNEL_OK Timer was inserted or was already RUNNING.
 * @retval NXT_KERNEL_BAD_OBJECT Timer magic or type is invalid.
 * @note Starting an already running timer does not reset its expiry.
 */
nxt_kernel_status_t __nxt_internal_timer_start (nxt_timer_t *timer );


/**
 * @brief Stop a running timer and remove its timeout registration.
 * @param[in,out] timer Initialized timer to stop.
 * @retval NXT_KERNEL_OK Timer was removed or was already STOPPED.
 * @retval NXT_KERNEL_BAD_OBJECT Timer magic or type is invalid.
 */
nxt_kernel_status_t __nxt_internal_timer_stop (nxt_timer_t *timer );


/**
 * @brief Restart a timer for a full period from the current tick.
 * @param[in,out] timer Initialized timer to restart.
 * @retval NXT_KERNEL_OK Timer is scheduled with a fresh relative period.
 * @retval NXT_KERNEL_BAD_OBJECT Timer magic or type is invalid.
 * @return An error returned by stop or start.
 */
nxt_kernel_status_t __nxt_internal_timer_restart (nxt_timer_t *timer );


/**
 * @brief Replace a timer's period and restart it when running.
 * @param[in,out] timer Initialized timer to modify.
 * @param[in] period_tick New nonzero period in kernel ticks.
 * @retval NXT_KERNEL_OK Period stored; a running timer was restarted.
 * @retval NXT_KERNEL_BAD_OBJECT Timer magic or type is invalid.
 * @retval NXT_KERNEL_INVALID_PARAM @p period_tick is zero.
 * @note A stopped timer keeps the new period without being started.
 */
nxt_kernel_status_t __nxt_internal_timer_change_period(nxt_timer_t *timer, uint32_t period_tick);

/**
 * @brief Return a timer's logical running state.
 * @param[in] timer Timer to query.
 * @return NXT_TIMER_RUNNING or NXT_TIMER_STOPPED.
 * @note Invalid objects are reported as NXT_TIMER_STOPPED.
 */
nxt_timer_state_t __nxt_internal_timer_get_state( nxt_timer_t *timer);

/**
 * @brief Return ticks remaining until a running timer expires.
 * @param[in] timer Timer to query.
 * @return Positive remaining tick count, or 0U when invalid, stopped, or due.
 * @note Uses nxt_kernel_get_tick() while expiry is based on the timeout
 * manager's counter; correct results assume both counters remain synchronized.
 */
uint32_t __nxt_internal_timer_get_remaining( nxt_timer_t *timer);

/**
 * @brief Test whether a timer's logical state is RUNNING.
 * @param[in] timer Timer to query.
 * @retval true Timer is valid and marked RUNNING.
 * @retval false Timer is invalid or not running.
 */
bool __nxt_internal_timer_is_running (nxt_timer_t *timer );


#ifdef __cplusplus
}
#endif


#endif /* NXT_TIMER_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
