/******************************************************************************
 * @file    nxt_timeout.c
 * @author  NxtCore-SRT
 * @brief   Kernel timeout management implementation.
 *
 * Features:
 *
 *  - Ordered timeout queue
 *  - Insert timeout
 *  - Remove timeout
 *  - Tick processing
 *  - Callback expiration
 *
 * Architecture:
 *
 *                  Hardware Tick
 *                       |
 *                       v
 *              nxt_timeout_tick()
 *                       |
 *                       v
 *              Expired timeout list
 *                       |
 *                       v
 *              Object callback
 *
 ******************************************************************************/

#include "nxt_timeout.h"

#include "nxt_scheduler.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

/* ============================================================================
 * Timeout Manager
 * ==========================================================================*/
typedef struct
{
    /* Active timeout list : Sorted by expiry_tick */
    nxt_list_t timeout_list;

    /* Current kernel tick */
    uint32_t current_tick;

} nxt_timeout_manager_t;


/* Global timeout manager */
static nxt_timeout_manager_t g_timeout_manager;


/* ============================================================================
 * Internal helpers
 * ==========================================================================*/
/**
 * @brief Insert timeout into sorted list.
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

    /* Calculate absolute expiry */
    timeout->expiry_tick = g_timeout_manager.current_tick +  ticks;
    timeout->state       = NXT_TIMEOUT_ACTIVE;

    /* Insert sorted*/
    nxt_timeout_insert_sorted(timeout);

    nxt_kernel_exit_critical(state);

}


/* ============================================================================
 * Remove timeout
 * ==========================================================================*/
NXT_SECTION_KERNEL
void nxt_timeout_remove(nxt_timeout_t *timeout) {

    uint32_t state;

    if(timeout == NULL) {
        return;
    }

    state = nxt_kernel_enter_critical();

    if(timeout->state == NXT_TIMEOUT_ACTIVE) {

        nxt_list_remove(
            &g_timeout_manager.timeout_list,
            &timeout->node
        );

        timeout->state       = NXT_TIMEOUT_IDLE;
        timeout->expiry_tick = 0;
        timeout->owner       = NULL;
        timeout->callback    = NULL;

    }

    nxt_kernel_exit_critical(state);

}


/* ============================================================================
 * Kernel tick processing
 *
 * Called from SysTick ISR
 * ==========================================================================*/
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

        /* Execute owner callback */
        if(timeout->callback != NULL) {
            timeout->callback(timeout);
        }

        /* Mark available again */
        timeout->state = NXT_TIMEOUT_IDLE;

    }
}



/* ============================================================================
 * Get current tick
 * ==========================================================================*/
NXT_SECTION_KERNEL
uint32_t nxt_timeout_get_tick(void) {
    return g_timeout_manager.current_tick;
}



/* ============================================================================
 * Check active
 * ==========================================================================*/
NXT_SECTION_KERNEL
bool nxt_timeout_is_active( const nxt_timeout_t *timeout) {

    if(timeout == NULL) {
        return false;
    }

    return  (timeout->state == NXT_TIMEOUT_ACTIVE);
}