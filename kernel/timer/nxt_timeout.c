/******************************************************************************
 * @file    nxt_timeout.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Kernel timeout management implementation.
 *
 * @details
 * Owns a single ordered intrusive list and independent wrapping tick counter.
 * Insert/remove operations enter kernel critical sections; tick processing is
 * called by nxt_kernel_tick() while its surrounding critical section is held.
 *
 * @note
 * Equal expiry values preserve insertion order because insertion advances past
 * existing equal entries.
 *
 * @warning
 * nxt_timeout_remove() unconditionally unlinks the supplied node. Tick
 * processing unconditionally sets an expired object to IDLE after its callback,
 * even when the callback has reinserted that object.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 *
 ******************************************************************************/

#include "nxt_timeout.h"

#include "nxt_scheduler.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

/* ============================================================================
 * Timeout Manager
 * ==========================================================================*/
/** @brief Global ordered timeout-list state and its independent tick counter. */
typedef struct
{
    nxt_list_t timeout_list; /**< Active nodes sorted by expiry_tick. */

    uint32_t current_tick; /**< Wrapping tick incremented by nxt_timeout_tick(). */

} nxt_timeout_manager_t;


/** @brief Single timeout manager used by all kernel objects. */
static nxt_timeout_manager_t g_timeout_manager;


/* ============================================================================
 * Internal helpers
 * ==========================================================================*/
/**
 * @brief Insert a timeout into expiry order.
 * @param[in,out] timeout Initialized unlinked timeout with expiry_tick set.
 * @note Nodes with equal expiries are inserted after existing equal nodes.
 * @pre Serialized access is held and @p timeout is not currently linked.
 */
static void nxt_timeout_insert_sorted (nxt_timeout_t *timeout) {

    nxt_list_node_t *node;

    node = g_timeout_manager.timeout_list.head;

    while(node != NULL) {

        nxt_timeout_t *current;

        current = NXT_CONTAINER_OF(
                    node,
                    nxt_timeout_t,
                    node);

        /* Insert before first larger expiry */
        if((int32_t) (timeout->expiry_tick - current->expiry_tick) < 0) {

            nxt_list_insert_before(
                &g_timeout_manager.timeout_list,
                node,
                &timeout->node
            );
            return;
        }

        node = node->next;
    }

    /* Insert at end */
    nxt_list_push_back(
        &g_timeout_manager.timeout_list,
        &timeout->node
    );

}


/* ============================================================================
 * Initialize timeout manager
 * ==========================================================================*/
/* Reset the manager atomically during kernel initialization. */
NXT_SECTION_KERNEL
void nxt_timeout_init(void)
{
    uint32_t state;

    state = nxt_kernel_enter_critical();

    nxt_list_init(
        &g_timeout_manager.timeout_list
    );

    g_timeout_manager.current_tick = 0;

    nxt_kernel_exit_critical(state);

}

/* ============================================================================
 * Timeout object init
 * ==========================================================================*/
/* Reset scalar metadata; embedded list links are intentionally untouched. */
NXT_SECTION_KERNEL
void nxt_timeout_object_init(nxt_timeout_t *timeout)
{
    if(timeout == NULL)
        return;

    timeout->expiry_tick = 0;
    timeout->owner       = NULL;
    timeout->callback    = NULL;
    timeout->state       = NXT_TIMEOUT_IDLE;
}

/* ============================================================================
 * Insert timeout
 * ==========================================================================*/
/* Reposition an active object or add an inactive one at current_tick + ticks. */
NXT_SECTION_KERNEL
void nxt_timeout_insert (nxt_timeout_t *timeout, uint32_t ticks) {

    uint32_t state;

    if(timeout == NULL) {
        return;
    }

    state = nxt_kernel_enter_critical();

    /* Remove old timeout if active */
    if(timeout->state == NXT_TIMEOUT_ACTIVE) {
        nxt_list_remove(
            &g_timeout_manager.timeout_list,
            &timeout->node
        );
    }

    /* Unsigned addition provides natural tick-counter wraparound. */
    timeout->expiry_tick = g_timeout_manager.current_tick +  ticks;
    timeout->state       = NXT_TIMEOUT_ACTIVE;

    /* Insert sorted*/
    nxt_timeout_insert_sorted(timeout);

    nxt_kernel_exit_critical(state);

}


/* ============================================================================
 * Remove timeout
 * ==========================================================================*/
/* Unlink without checking state, matching current caller-owned invariants. */
NXT_SECTION_KERNEL
void nxt_timeout_remove(nxt_timeout_t *timeout) {

    uint32_t state;

    if(timeout == NULL) {
        return;
    }

    state = nxt_kernel_enter_critical();

    if (timeout->state == NXT_TIMEOUT_ACTIVE &&
        timeout->node.owner == &g_timeout_manager.timeout_list) {
        nxt_list_remove(
            &g_timeout_manager.timeout_list,
            &timeout->node
        );

        timeout->state       = NXT_TIMEOUT_IDLE;
        timeout->expiry_tick = 0;
    }

    nxt_kernel_exit_critical(state);

}


/* ============================================================================
 * Kernel tick processing
 *
 * Called from SysTick ISR
 * ==========================================================================*/
/* Expire all due head entries and execute their callbacks synchronously. */
NXT_SECTION_KERNEL
void nxt_timeout_tick(void)
{
    nxt_timeout_t *timeout;

    /* Increment kernel time */
    g_timeout_manager.current_tick++;

    while(1)
    {
        nxt_list_node_t *head;

        head = g_timeout_manager.timeout_list.head;

        /* No timers */
        if(head == NULL) {
            break;
        }

        timeout =  NXT_CONTAINER_OF(
                        head,
                        nxt_timeout_t,
                        node);

        /* Head timeout not expired.
         *
         * Since list is sorted,
         * remaining timers are not expired.
         */
        if((int32_t)  (g_timeout_manager.current_tick - timeout->expiry_tick) < 0) {
            break;
        }

        /* Remove expired timeout*/
        nxt_list_remove(
            &g_timeout_manager.timeout_list,
            &timeout->node
        );

        timeout->state = NXT_TIMEOUT_EXPIRED;

        /* The callback may manipulate timeout state or reinsert this object. */
        if(timeout->callback != NULL) {
            timeout->callback(timeout);
        }

        /* This also overwrites ACTIVE if the callback reinserted the object. */
        timeout->state = NXT_TIMEOUT_IDLE;

    }
}



/* ============================================================================
 * Get current tick
 * ==========================================================================*/
/* Return the timeout manager's counter without additional synchronization. */
NXT_SECTION_KERNEL
uint32_t nxt_timeout_get_tick(void) {
    return g_timeout_manager.current_tick;
}



/* ============================================================================
 * Check active
 * ==========================================================================*/
/* Report the state field only; list membership is not inspected. */
NXT_SECTION_KERNEL
bool nxt_timeout_is_active( const nxt_timeout_t *timeout) {

    if(timeout == NULL) {
        return false;
    }

    return  (timeout->state == NXT_TIMEOUT_ACTIVE);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
