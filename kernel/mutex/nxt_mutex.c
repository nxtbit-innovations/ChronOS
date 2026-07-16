/******************************************************************************
 * @file    nxt_mutex.c
 * @author  NxtCore-SRT
 * @brief   Kernel mutex implementation.
 *
 * Features:
 *  - Mutex initialization
 *  - Ownership tracking
 *  - Recursive locking
 *  - Blocking
 *  - Timeout support
 *  - Direct ownership transfer
 *
 * Future:
 *  - Priority inheritance
 ******************************************************************************/

#include "nxt_mutex.h"
#include "nxt_scheduler.h"
#include "nxt_object.h"
#include "nxt_api_section.h"
#include "nxt_kernel.h"

/* =========================================================
 * INTERNAL MUTEX VALIDATION
 * ========================================================= */

static bool nxt_mutex_validate( nxt_mutex_t *mutex) {
    
    if(mutex == NULL) {
        return false;
    }

    if(mutex->obj_header.magic != NXT_OBJECT_MAGIC) {
        return false;
    }

    if(mutex->obj_header.type != NXT_OBJECT_MUTEX) {
        return false;
    }

    return true;
}

/* =========================================================
 * INTERNAL MUTEX TIMEOUT CALLBACK
 * ========================================================= */
NXT_SECTION_KERNEL
static void nxt_mutex_timeout_cb(nxt_tcb_t *tcb)
{
    nxt_mutex_t *mutex;

    if(tcb == NULL){
        return;
    }

    mutex = (nxt_mutex_t *)tcb->wait_object;
    if(mutex == NULL){
        return;
    }

    /* Remove task from mutex wait queue */
    nxt_list_remove(
        &mutex->wait_list,
        &tcb->wait_node);
}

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
        NXT_OBJECT_FLAG_KERNEL | NXT_OBJECT_FLAG_STATIC );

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
    uint32_t status;
    nxt_tcb_t *current;

    if(!nxt_mutex_validate(mutex)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    current = nxt_scheduler_get_current();
    if (current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    status = nxt_kernel_enter_critical();

    /* Mutex is available */
    if (mutex->owner == NULL) {
        mutex->owner = current;
        mutex->state = NXT_MUTEX_LOCKED;
        mutex->lock_count = 1;

        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_OK;
    }

    /* Recursive locking */
    if (mutex->owner == current) {
        mutex->lock_count++;
        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_OK;
    }

    /*
     * Mutex owned by another task
     * Non blocking request
     */
    if(timeout == NXT_NO_WAIT) {
        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_BUSY;
    }

    /* Prepare waiting state */
    current->wait_object       = mutex;
    current->timeout_cb        = nxt_mutex_timeout_cb;
    current->wait_result       = NXT_KERNEL_SYSBLOCK;
    current->wait_timeout_tick = 0;
    
    /* Add task into mutex wait queue */
    nxt_list_push_back(
            &mutex->wait_list,
            &current->wait_node);

    /* Setup timeout */
    if(timeout != NXT_WAIT_FOREVER) {
        uint32_t now = nxt_kernel_get_tick();
        current->wait_timeout_tick = now + timeout;

        nxt_scheduler_timeout_insert(current);
    }
    else {
        current->wait_timeout_tick =  0;
    }    
    
    nxt_kernel_exit_critical(status);

    /* Block current task */
    nxt_scheduler_block_current();

    return current->wait_result;
}

/*=============================================================================
 * Unlock Mutex
 *============================================================================*/
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_mutex_unlock(nxt_mutex_t *mutex) {
    nxt_tcb_t *current = NULL;
    nxt_tcb_t *next = NULL;
    uint32_t irq_state = 0U;

    if (!nxt_mutex_validate(mutex)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    current = nxt_scheduler_get_current();
    if (current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    irq_state = nxt_kernel_enter_critical();

    /* Only owner can unlock */
    if (mutex->owner != current) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_PERMISSION_DENIED;
    }

    /* Recursive unlock */
    if (mutex->lock_count > 1) {
        mutex->lock_count--;
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_OK;
    }

    /* Wake waiting task: direct ownership transfer */
    if (!nxt_list_is_empty(&mutex->wait_list)) {
        /* Select first waiter */
        next = NXT_CONTAINER_OF(
                    mutex->wait_list.head,
                    nxt_tcb_t,
                    wait_node);

        /* Remove from mutex queue */
        nxt_list_remove(
                &mutex->wait_list,
                &next->wait_node);

        /* Remove timeout tracking */
        if (next->wait_timeout_tick != 0) {
            nxt_scheduler_timeout_remove(next);
        }

        /* Direct transfer ownership */
        mutex->owner = next;
        mutex->lock_count = 1;
        mutex->state = NXT_MUTEX_LOCKED;

        /* Wake task */
        next->wait_result       = NXT_KERNEL_OK;
        next->wait_object       = NULL;
        next->wait_timeout_tick = 0;
        next->timeout_cb        = NULL;

        /* Move BLOCKED -> READY */
        nxt_scheduler_ready_task(next);

        nxt_kernel_exit_critical(irq_state);

        nxt_scheduler_schedule();

        return NXT_KERNEL_OK;
    }

    /* Release mutex */
    mutex->owner = NULL;
    mutex->lock_count = 0;
    mutex->state = NXT_MUTEX_UNLOCKED;

    nxt_kernel_exit_critical(irq_state);

    return NXT_KERNEL_OK;
}