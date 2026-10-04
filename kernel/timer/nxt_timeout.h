/******************************************************************************
 * @file    nxt_timeout.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Kernel timeout management subsystem.
 *
 * @details
 * Maintains a single intrusive list ordered by absolute 32-bit expiry tick for
 * blocking objects and software timers. Each owner supplies a callback, keeping
 * the timeout manager independent of object-specific wakeup behavior.
 *
 * @note
 * nxt_kernel_tick() calls nxt_timeout_tick() while the kernel critical section
 * is held. Ordering and expiry comparisons use signed subtraction for tick-wrap
 * handling and therefore assume relative intervals below 2^31 ticks.
 *
 * @warning
 * Callbacks run synchronously in kernel tick/interrupt context with interrupts
 * masked and must not block. Removing an inactive object is unsafe because the
 * current implementation unconditionally unlinks its node.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_TIMEOUT_H
#define NXT_TIMEOUT_H


#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ==========================================================================*/
#include <stdint.h>
#include <stdbool.h>

#include "nxt_list.h"


/* ============================================================================
 * Forward declaration
 * ==========================================================================*/
struct nxt_timeout;

/* ============================================================================
 * Timeout callback
 * ==========================================================================*/
/**
 * @brief Timeout expiration callback.
 *
 * Called when timeout expires.
 *
 * Execution context:
 * - Normally called from SysTick/kernel tick context.
 *
 * The callback MUST NOT block.
 *
 * @param[in,out] timeout Expired object, already removed from the active list
 *                        and temporarily marked NXT_TIMEOUT_EXPIRED.
 * @warning The callback executes synchronously from kernel tick context and
 * must not block or assume interrupts are enabled.
 */
typedef void (*nxt_timeout_callback_t) (struct nxt_timeout *timeout);


/* ============================================================================
 * Timeout State
 * ==========================================================================*/
/** @brief Intrusive timeout-object lifecycle. */
typedef enum
{
    NXT_TIMEOUT_IDLE = 0, /**< Object is not considered active. */
    NXT_TIMEOUT_ACTIVE, /**< Node is inserted into the timeout list. */
    NXT_TIMEOUT_EXPIRED, /**< Callback is currently processing expiry. */
    NXT_TIMEOUT_STOPPED, /**< Reserved stopped state; implementation never sets it. */
} nxt_timeout_state_t;



/* ============================================================================
 * Timeout Object
 * ==========================================================================*/

/**
 * @brief Generic kernel timeout object.
 *
 * Every blocking kernel object owns or references one timeout object.
 *
 * Example:
 *
 * TCB
 *  |
 *  +--> nxt_timeout_t
 *
 *
 * Mutex:
 *
 * TCB
 *  |
 *  +--> timeout
 *          |
 *          +--> mutex_timeout_callback()
 *
 */
typedef struct nxt_timeout
{

    /* Timeout queue node */
    nxt_list_node_t node; /**< Intrusive membership in the ordered timeout list. */

    /* Absolute expiry tick */
    uint32_t expiry_tick; /**< Absolute wrapping expiry tick. */

    /* Object owner */
    void *owner; /**< Object-specific owner supplied to its callback logic. */

    /* Expiration callback */
    nxt_timeout_callback_t callback; /**< Optional synchronous expiry callback. */

    /* Timeout state */
    nxt_timeout_state_t state; /**< Current timeout lifecycle state. */

} nxt_timeout_t;


/* ============================================================================
 * Timeout Manager API
 * ==========================================================================*/
/**
 * @brief Initialize timeout manager.
 *
 * Clears the global list and resets its independent tick counter to zero inside
 * a kernel critical section.
 * @pre No active timeout nodes may still require preservation.
 */
void nxt_timeout_init(void);

/**
 * @brief Initialize timeout object metadata.
 *
 * @param[out] timeout Object to mark idle with zero expiry and NULL owner/callback.
 * @note A NULL pointer is ignored. The embedded node links are not initialized.
 * @warning Call only while the object is not linked in the timeout list.
 */
void nxt_timeout_object_init(nxt_timeout_t *timeout);

/**
 * @brief Insert timeout into timeout queue.
 *
 * @param[in,out] timeout Initialized object to insert or reposition.
 * @param[in] ticks Relative ticks from the manager's current tick; zero expires
 *                  on the next processing call.
 *
 * Example:
 *
 * current tick = 1000
 * ticks = 500
 *
 * expiry = 1500
 * @note An already ACTIVE timeout is removed before its new expiry is inserted.
 * @warning @p ticks must be less than 2^31 for signed wrap comparisons to remain
 * unambiguous. A NULL pointer is ignored.
 */
void nxt_timeout_insert (nxt_timeout_t *timeout, uint32_t ticks);


/**
 * @brief Remove timeout from queue.
 *
 * Used when:
 *
 * - mutex acquired before timeout
 * - task wakes early
 * - timer stopped
 *
 * @param[in,out] timeout Active object to unlink and mark IDLE.
 * @warning The implementation removes the node regardless of state. Passing an
 * IDLE, EXPIRED, STOPPED, or never-inserted object can corrupt the list.
 */
void nxt_timeout_remove (nxt_timeout_t *timeout);


/**
 * @brief Process kernel tick.
 *
 * Called by nxt_kernel_tick() once per kernel tick.
 *
 * Example:
 *
 * SysTick_Handler()
 * {
 *      nxt_timeout_tick();
 * }
 *
 * @note Removes all expired head entries in order, invokes callbacks, then sets
 * each object's state to IDLE even if its callback reinserted it.
 * @warning Must execute with serialized access to the global timeout list.
 */
void nxt_timeout_tick(void);


/**
 * @brief Get current kernel tick.
 *
 * @return Timeout manager's wrapping tick value.
 * @note This counter is distinct from nxt_kernel_get_tick(), although the
 * active kernel tick path normally advances them together.
 */
uint32_t nxt_timeout_get_tick(void);


/**
 * @brief Check if timeout is active.
 *
 * @param[in] timeout Timeout object to inspect.
 *
 * @retval true state equals NXT_TIMEOUT_ACTIVE.
 * @retval false Pointer is NULL or state is not ACTIVE.
 * @note A periodic software timer can be linked while reporting false because
 * tick processing overwrites its callback's ACTIVE state with IDLE.
 */
bool nxt_timeout_is_active ( const nxt_timeout_t *timeout);



#ifdef __cplusplus
}
#endif


#endif /* NXT_TIMEOUT_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
