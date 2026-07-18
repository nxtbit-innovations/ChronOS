/******************************************************************************
 * @file    nxt_timeout.h
 * @author  NxtCore-SRT
 * @brief   Kernel timeout management subsystem.
 *
 * The timeout manager provides a common timing mechanism for all
 * kernel objects that can block.
 *
 * Supported users:
 *
 *  - Task delay
 *  - Mutex timeout
 *  - Semaphore timeout
 *  - Queue timeout
 *  - Event timeout
 *  - Software timers
 *
 * Architecture:
 *
 *          Hardware Tick
 *                |
 *                v
 *          nxt_timeout_tick()
 *                |
 *        +-------+--------+
 *        |                |
 *        v                v
 *   Task wakeup     Object timeout
 *
 * The timeout manager does not know about kernel objects.
 * Each object provides its own expiration callback.
 *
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
 * @param timeout Timeout object.
 */
typedef void (*nxt_timeout_callback_t) (struct nxt_timeout *timeout);


/* ============================================================================
 * Timeout State
 * ==========================================================================*/
typedef enum
{
    NXT_TIMEOUT_IDLE = 0, /* Timeout object is inactive */
    NXT_TIMEOUT_ACTIVE,   /* Timeout is inserted into timeout queue */
    NXT_TIMEOUT_EXPIRED,  /* Timeout expired */
    NXT_TIMEOUT_STOPPED,  /* Timeout stopped */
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
    nxt_list_node_t node;

    /* Absolute expiry tick */
    uint32_t expiry_tick;

    /* Object owner */
    void *owner;

    /* Expiration callback */
    nxt_timeout_callback_t callback;

    /* Timeout state */
    nxt_timeout_state_t state;

} nxt_timeout_t;


/* ============================================================================
 * Timeout Manager API
 * ==========================================================================*/
/**
 * @brief Initialize timeout manager.
 *
 * Called during kernel initialization.
 */
void nxt_timeout_init(void);

/**
 * @brief Initilize timeout object.
 *
 * @param timeout Timeout object pointer.
 *
 */
void nxt_timeout_object_init(nxt_timeout_t *timeout);

/**
 * @brief Insert timeout into timeout queue.
 *
 * @param timeout Timeout object.
 * @param ticks Number of ticks from now.
 *
 * Example:
 *
 * current tick = 1000
 * ticks = 500
 *
 * expiry = 1500
 *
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
 */
void nxt_timeout_remove (nxt_timeout_t *timeout);


/**
 * @brief Process kernel tick.
 *
 * Called from hardware timer ISR.
 *
 * Example:
 *
 * SysTick_Handler()
 * {
 *      nxt_timeout_tick();
 * }
 *
 */
void nxt_timeout_tick(void);


/**
 * @brief Get current kernel tick.
 *
 * @return Current tick value.
 */
uint32_t nxt_timeout_get_tick(void);


/**
 * @brief Check if timeout is active.
 *
 * @param timeout Timeout object.
 *
 * @return true if active.
 */
bool nxt_timeout_is_active ( const nxt_timeout_t *timeout);



#ifdef __cplusplus
}
#endif


#endif /* NXT_TIMEOUT_H */