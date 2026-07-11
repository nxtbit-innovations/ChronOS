/**
 ******************************************************************************
 * @file    nxt_mutex.h
 * @author  NxtCore-SRT
 * @brief   Kernel mutex object.
 *
 * A mutex provides mutual exclusion for shared resources.
 *
 * Features:
 *  - Ownership tracking
 *  - Recursive locking
 *  - Wait queue
 *  - Priority inheritance (future)
 *
 ******************************************************************************
 */

#ifndef NXT_MUTEX_H
#define NXT_MUTEX_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Includes
 * ==========================================================================*/
#include <stdint.h>
#include <stdbool.h>

#include "nxt_object.h"
#include "nxt_list.h"
#include "nxt_task.h"


#define NXT_NO_WAIT        (0U)

#ifndef NXT_WAIT_FOREVER
#define NXT_WAIT_FOREVER   (0xFFFFFFFFUL)
#endif

/* ============================================================================
 * Mutex State
 * ==========================================================================*/
typedef enum
{
    NXT_MUTEX_UNLOCKED = 0,
    NXT_MUTEX_LOCKED

} nxt_mutex_state_t;


/* ============================================================================
 * Mutex Object
 * ==========================================================================*/
typedef struct
{
    /*
     *---------------------------------------------------------
     * Kernel object header
     *--------------------------------------------------------- */
    nxt_object_header_t obj_header;

    /*---------------------------------------------------------
     * Mutex state
     *--------------------------------------------------------- */
    nxt_mutex_state_t state;

    /*---------------------------------------------------------
     * Current owner
     *---------------------------------------------------------
     * NULL when unlocked.
     */
    nxt_tcb_t *owner;

    /*---------------------------------------------------------
     * Recursive lock count
     *---------------------------------------------------------
     * 0 = unlocked
     * 1 = locked once
     * >1 = recursive lock
     */
    uint32_t lock_count;

    /*---------------------------------------------------------
     * Waiting task list
     *---------------------------------------------------------
     * Tasks blocked waiting for this mutex.
     */
    nxt_list_t wait_list;

#if (NXT_CONFIG_MUTEX_PRIORITY_INHERITANCE == 1)
    /*---------------------------------------------------------
     * Priority inheritance
     *--------------------------------------------------------- */
    /* Owner priority before inheritance */
    uint32_t owner_original_priority;

#endif

} nxt_mutex_t;


/* ============================================================================
 * Internal Kernel API
 * ==========================================================================*/

/**
 * @brief Initialize a mutex object.
 *
 * @param mutex Pointer to mutex.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_mutex_init(nxt_mutex_t *mutex);


/**
 * @brief Lock a mutex.
 *
 * Blocks the calling task if the mutex
 * is already owned by another task.
 *
 * @param mutex Pointer to mutex.
 * @param timeout Timeout in ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_mutex_lock( nxt_mutex_t *mutex, uint32_t timeout);


/**
 * @brief Unlock a mutex.
 *
 * @param mutex Pointer to mutex.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t __nxt_internal_mutex_unlock(nxt_mutex_t *mutex);


#ifdef __cplusplus
}
#endif

#endif /* NXT_MUTEX_H */