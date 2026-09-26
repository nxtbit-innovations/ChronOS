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
#include "nxt_trace.h"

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
 * INTERNAL MUTEX HELPERS
 * ========================================================= */
static bool nxt_mutex_is_waiter_linked(nxt_mutex_t *mutex, nxt_tcb_t *tcb)
{
    nxt_list_node_t *node;

    if (mutex == NULL || tcb == NULL) {
        return false;
    }

    node = mutex->wait_list.head;
    while (node != NULL) {
        if (node == &tcb->wait_node) {
            return true;
        }
        node = node->next;
    }

    return false;
}

static void nxt_mutex_clear_wait_state(nxt_tcb_t *tcb)
{
    if (tcb == NULL) {
        return;
    }

    tcb->wait_state = NXT_WAIT_STATE_IDLE;
    tcb->wait_object = NULL;
}

/* =========================================================
 * INTERNAL MUTEX TIMEOUT CALLBACK
 * ========================================================= */
NXT_SECTION_KERNEL
static void nxt_mutex_timeout_cb(nxt_timeout_t *timeout)
{
    nxt_tcb_t   *tcb;
    nxt_mutex_t *mutex;

    if (timeout == NULL) {
        return;
    }

    /* Timeout owner is the blocked task */
    tcb = (nxt_tcb_t *)timeout->owner;
    if (tcb == NULL) {
        return;
    }

    mutex = (nxt_mutex_t *)tcb->wait_object;
    if (mutex == NULL) {
        return;
    }

    if (tcb->wait_state != NXT_WAIT_STATE_MUTEX_WAITING) {
        return;
    }

    if (!nxt_mutex_is_waiter_linked(mutex, tcb)) {
        nxt_mutex_clear_wait_state(tcb);
        return;
    }

    /* Remove task from mutex wait queue */
    nxt_list_remove(
        &mutex->wait_list,
        &tcb->wait_node);

    /* Update task/syscall result */
    tcb->wait_result = NXT_KERNEL_TIMEOUT;
    if (tcb->pending_syscall) {
        tcb->pending_syscall->ret = NXT_KERNEL_TIMEOUT;
        tcb->pending_syscall = NULL;
    }

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MUTEX_TIMEOUT,
        &mutex->obj_header,
        tcb->obj_header.id,
        NXT_KERNEL_TIMEOUT
    );

    /* Clear wait information */
    nxt_mutex_clear_wait_state(tcb);

    /* Clear timeout ownership */
    timeout->owner    = NULL;
    timeout->callback = NULL;

    /* Make task ready */
    nxt_scheduler_ready_task(tcb);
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

    status = nxt_object_register(&mutex->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    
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
        current->wait_state = NXT_WAIT_STATE_IDLE;

        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_OK;
    }

    /* Recursive locking */
    if (mutex->owner == current) {
        mutex->lock_count++;
        current->wait_state = NXT_WAIT_STATE_IDLE;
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
    current->wait_state        = NXT_WAIT_STATE_MUTEX_WAITING;
    current->wait_result       = NXT_KERNEL_SYSBLOCK;

    current->timeout.owner    = current;
    current->timeout.callback = nxt_mutex_timeout_cb;

    /* Add task into mutex wait queue */
    nxt_list_push_back(
            &mutex->wait_list,
            &current->wait_node);

    /* Setup timeout */
    if(timeout != NXT_WAIT_FOREVER) {
        nxt_timeout_insert(
            &current->timeout,
            timeout
        );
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
        nxt_timeout_remove(&next->timeout);

        /* Direct transfer ownership */
        mutex->owner = next;
        mutex->lock_count = 1;
        mutex->state = NXT_MUTEX_LOCKED;

        /* Wake task */
        next->wait_result = NXT_KERNEL_OK;
        nxt_mutex_clear_wait_state(next);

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