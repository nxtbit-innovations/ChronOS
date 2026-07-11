/******************************************************************************
 * @file    nxt_mutex.c
 * @author  NxtCore-SRT
 * @brief   Kernel mutex implementation.
 *
 * Phase 1 Features
 * ----------------
 *  - Mutex initialization
 *  - Ownership tracking
 *  - Recursive locking
 *  - Basic unlock
 *
 * Future Features
 * ----------------
 *  - Blocking
 *  - Timeout
 *  - Priority inheritance
 ******************************************************************************/

#include "nxt_mutex.h"
#include "nxt_scheduler.h"
#include "nxt_object.h"
#include "nxt_api_section.h"

/*=============================================================================
 * Initialize Mutex
 *============================================================================*/
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_mutex_init(nxt_mutex_t *mutex)
{
    nxt_kernel_status_t status;
    if (mutex == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    /* Initialize kernel object header */
    status = nxt_object_init(
        (nxt_object_header_t*)&mutex->obj_header, 
        NXT_OBJECT_MUTEX, 
        NXT_PRIV_KERNEL,
        NXT_PERM_NONE,
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC
    );

    if (status != NXT_KERNEL_OK) {
        return status;
    }

    /* Initialize mutex state */
    mutex->state      = NXT_MUTEX_UNLOCKED;
    mutex->owner      = NULL;
    mutex->lock_count = 0;

    /* Initialize waiting list */
    nxt_list_init(&mutex->wait_list);

#if (NXT_CONFIG_MUTEX_PRIORITY_INHERITANCE == 1)
    mutex->owner_original_priority = 0;
#endif

    return NXT_KERNEL_OK;
}

/*=============================================================================
 * Lock Mutex
 *============================================================================*/
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_mutex_lock(nxt_mutex_t *mutex, uint32_t timeout) {
    (void)timeout;

    nxt_tcb_t *current;

    if (mutex == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    /* Validate mutex object */
    if (mutex->obj_header.magic != NXT_OBJECT_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    current = nxt_scheduler_get_current();

    if (current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    /* Mutex is free */
    if (mutex->owner == NULL) {
        mutex->owner = current;
        mutex->state = NXT_MUTEX_LOCKED;
        mutex->lock_count = 1;

        return NXT_KERNEL_OK;
    }

    /* Recursive lock */
    if (mutex->owner == current) {
        mutex->lock_count++;
        return NXT_KERNEL_OK;
    }

    /*
     * Mutex owned by another task
     * Non blocking request
     */
    if(timeout == NXT_NO_WAIT) {
        return NXT_KERNEL_BUSY;
    }

    /* Add task into mutex wait queue */
    nxt_list_push_back(
            &mutex->wait_list,
            &current->wait_node);

    /* Store wait information  */
    current->wait_object  = mutex;
    current->wait_timeout = timeout;
    current->wait_result  = NXT_KERNEL_BUSY;

    /* Block current task */
    nxt_scheduler_block_current();

    return current->wait_result;
}

/*=============================================================================
 * Unlock Mutex
 *============================================================================*/
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_mutex_unlock( nxt_mutex_t *mutex) {
    nxt_tcb_t *current;
    nxt_tcb_t *next;

    if (mutex == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    /* Validate mutex object */
    if (mutex->obj_header.magic != NXT_OBJECT_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    current = nxt_scheduler_get_current();

    if (current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    /* Only owner can unlock */
    if (mutex->owner != current) {
        return NXT_KERNEL_PERMISSION_DENIED;
    }

    /* Recursive unlock */
    if (mutex->lock_count > 1) {
        mutex->lock_count--;

        return NXT_KERNEL_OK;
    }

    /* Wake waiting task :Direct ownership transfer */
    if(!nxt_list_is_empty(&mutex->wait_list)) {

        next = NXT_CONTAINER_OF(
                    mutex->wait_list.head,
                    nxt_tcb_t,
                    wait_node);

        /* Remove from wait list */
        nxt_list_remove(
                &mutex->wait_list,
                &next->wait_node);

        /* Transfer ownership */
        mutex->owner = next;
        mutex->lock_count = 1;
        mutex->state = NXT_MUTEX_LOCKED;

        /* Notify task */
        next->wait_result = NXT_KERNEL_OK;
        next->wait_object = NULL;

        /* Move BLOCKED -> READY */
        nxt_scheduler_ready_task(next);

        return NXT_KERNEL_OK;
    }

    /* Release mutex */
    mutex->owner = NULL;
    mutex->lock_count = 0;
    mutex->state = NXT_MUTEX_UNLOCKED;

    /*
     * Phase 2:
     * Wake highest-priority waiting task.
     */

    return NXT_KERNEL_OK;
}