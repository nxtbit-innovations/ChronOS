/******************************************************************************
 * @file    nxt_mutex.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements recursive mutex acquisition, waiting, and handoff.
 *
 * @details
 * Serializes mutex state with kernel critical sections, places contending TCBs
 * on an intrusive FIFO list, uses each task's embedded timeout for bounded
 * waits, and transfers ownership directly during the final unlock.
 *
 * @note
 * Priority inheritance is not implemented even when its configuration field
 * is present. Timeout callbacks execute from timeout tick processing.
 *
 * @warning
 * A mutex must outlive its owner and any tasks waiting for it.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_mutex.h"
#include "nxt_scheduler.h"
#include "nxt_object.h"
#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_trace_internal.h"
#include "chronos_config.h"

/* =========================================================
 * INTERNAL MUTEX VALIDATION
 * ========================================================= */

/**
 * @brief Performs the local pointer, magic, and type checks.
 * @param[in] mutex Mutex object to validate.
 * @retval true Pointer and header magic/type match a mutex.
 * @retval false Any local validation condition fails.
 * @note Deleted flags and registry membership are not checked.
 */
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
/**
 * @brief Searches a mutex wait list for a specific task node.
 * @param[in] mutex Mutex whose FIFO list is searched.
 * @param[in] tcb Task whose embedded wait node is sought.
 * @retval true The exact wait-node address is linked in the list.
 * @retval false Either pointer is NULL or the node is absent.
 */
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

/**
 * @brief Clears object-specific blocking ownership from a task.
 * @param[in,out] tcb Task to mark IDLE; NULL is ignored.
 * @note wait_result, pending_syscall, timeout owner/callback, and wait-node
 *       links are not cleared by this helper.
 */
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
/**
 * @brief Completes a finite mutex wait with NXT_KERNEL_TIMEOUT.
 * @param[in,out] timeout Embedded timeout whose owner is the blocked task.
 *
 * Validates the stored task wait state, removes a still-linked waiter, updates
 * the task and pending syscall, clears timeout ownership/callback, emits a
 * trace event, and returns the task to READY state.
 *
 * @note If the waiter is no longer linked, only its wait state/object is
 *       cleared before returning.
 */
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
        tcb->pending_syscall->state = NXT_SYSCALL_STATE_DONE;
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
    nxt_scheduler_schedule();
}

/*=============================================================================
 * Initialize Mutex
 *============================================================================*/
/* Initialize object metadata, lock state, FIFO wait list, and registration. */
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

    nxt_tcb_t *creator = nxt_scheduler_get_current();
    if (creator != NULL) {
        status = nxt_object_set_owner(&mutex->obj_header, creator);
        if (status != NXT_KERNEL_OK) {
            return status;
        }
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

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MUTEX_CREATE,
        &mutex->obj_header,
        0U,
        0U
    );

    return NXT_KERNEL_OK;
}

/*=============================================================================
 * Lock Mutex
 *============================================================================*/
/* Acquire immediately, recurse, fail non-blocking, or enqueue and block. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_mutex_lock(nxt_mutex_t *mutex, uint32_t timeout) {
    uint32_t status;
    nxt_tcb_t *current;

    if(!nxt_mutex_validate(mutex)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

#if !CONFIG_NXT_MUTEX_TIMEOUT
    if (timeout != NXT_NO_WAIT && timeout != NXT_WAIT_FOREVER) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
#endif

    current = nxt_scheduler_get_current();
    if (current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    status = nxt_kernel_enter_critical();

    /* Mutex is available */
    if (mutex->owner == NULL) {
        mutex->owner = current;
        current->mutexes_held++;
        mutex->state = NXT_MUTEX_LOCKED;
        mutex->lock_count = 1;
        current->wait_state = NXT_WAIT_STATE_IDLE;

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MUTEX_LOCK,
            &mutex->obj_header,
            current->obj_header.id,
            mutex->lock_count
        );

        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_OK;
    }

    /* Recursive locking */
    if (mutex->owner == current) {
#if !CONFIG_NXT_MUTEX_RECURSIVE
        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_UNSUPPORTED_OP;
#endif
        if (mutex->lock_count == UINT32_MAX) {
            nxt_kernel_exit_critical(status);
            return NXT_KERNEL_ERR;
        }
        mutex->lock_count++;
        current->wait_state = NXT_WAIT_STATE_IDLE;

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MUTEX_LOCK,
            &mutex->obj_header,
            current->obj_header.id,
            mutex->lock_count
        );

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
    if (timeout != NXT_WAIT_FOREVER && timeout > INT32_MAX) {
        nxt_kernel_exit_critical(status);
        return NXT_KERNEL_INVALID_PARAM;
    }

    current->wait_object       = mutex;
    current->wait_state        = NXT_WAIT_STATE_MUTEX_WAITING;
    current->wait_result       = NXT_KERNEL_SYSBLOCK;

    current->timeout.owner    = current;
    current->timeout.callback = nxt_mutex_timeout_cb;

    /* Add task into mutex wait queue */
    nxt_list_push_back(
            &mutex->wait_list,
            &current->wait_node);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MUTEX_WAIT,
        &mutex->obj_header,
        current->obj_header.id,
        timeout
    );

    /* Setup timeout */
    if(timeout != NXT_WAIT_FOREVER) {
        nxt_timeout_insert(
            &current->timeout,
            timeout
        );
    }

    /* Move to BLOCKED before releasing the wait-list protection. */
    nxt_scheduler_block_current();
    nxt_kernel_exit_critical(status);

    return current->wait_result;
}

/*=============================================================================
 * Unlock Mutex
 *============================================================================*/
/* Release recursion or directly hand ownership to the oldest waiter. */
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

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MUTEX_UNLOCK,
            &mutex->obj_header,
            current->obj_header.id,
            mutex->lock_count
        );

        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_OK;
    }

    current->mutexes_held--;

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
        next->mutexes_held++;
        mutex->lock_count = 1;
        mutex->state = NXT_MUTEX_LOCKED;

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MUTEX_UNLOCK,
            &mutex->obj_header,
            current->obj_header.id,
            0U
        );

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_MUTEX_LOCK,
            &mutex->obj_header,
            next->obj_header.id,
            mutex->lock_count
        );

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

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_MUTEX_UNLOCK,
        &mutex->obj_header,
        current->obj_header.id,
        0U
    );

    nxt_kernel_exit_critical(irq_state);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
