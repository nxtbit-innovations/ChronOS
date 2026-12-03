/******************************************************************************
 * @file    nxt_semaphore.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Kernel semaphore implementation.
 *
 * @details
 * Implements ownerless binary and counting semaphores with a FIFO intrusive
 * waiter list. Available takes decrement the counter. Gives transfer a token
 * directly to the oldest waiter, or increment the counter when no waiter is
 * present. Priority inheritance is not applicable because ownership is not
 * tracked.
 *
 * @note
 * Initialization creates object metadata but does not add the semaphore to the
 * central registry. Registration, if required, is the caller's responsibility.
 *
 * @note A blocking take requires task context with interrupts enabled.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_semaphore.h"
#include "nxt_scheduler.h"
#include "nxt_task.h"
#include "nxt_object.h"
#include "nxt_kernel.h"
#include "nxt_port.h"
#include "nxt_timeout.h"
#include "nxt_trace.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * CONFIGURATION
 * ============================================================================
 */

/*
 * Maximum value allowed for a semaphore counter.
 *
 * This prevents overflow of the counter when give() is called repeatedly.
 */
#ifndef NXT_SEMAPHORE_MAX_COUNT
#define NXT_SEMAPHORE_MAX_COUNT    UINT32_MAX
#endif


/* ============================================================================
 * INTERNAL HELPERS
 * ============================================================================
 */

/**
 * @brief Validates semaphore object metadata and lifecycle state.
 *
 * @param[in] semaphore Semaphore object to validate.
 *
 * @retval NXT_KERNEL_OK Object is a valid NXT_OBJECT_SEMAPHORE.
 * @retval NXT_KERNEL_NULL_PTR @p semaphore is NULL.
 * @return Another error from nxt_object_is_valid().
 */
static nxt_kernel_status_t nxt_semaphore_validate(
    const nxt_semaphore_t *semaphore)
{
    if (semaphore == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    return nxt_object_is_valid(
        &semaphore->object,
        NXT_OBJECT_SEMAPHORE);
}


/**
 * @brief Removes and updates the oldest semaphore waiter.
 *
 * The semaphore uses FIFO ordering for now.
 *
 * The first task in the wait queue is removed and returned to
 * the scheduler.
 *
 * @param[in,out] semaphore Semaphore whose FIFO is processed.
 *
 * @retval true A waiter was removed and its wait_result set to NXT_KERNEL_OK.
 * @retval false @p semaphore is NULL or no waiter was available.
 *
 * @pre The caller holds the kernel critical section.
 */
static bool nxt_semaphore_wake_one(
    nxt_semaphore_t *semaphore)
{
    nxt_list_node_t *node;

    if (semaphore == NULL)
    {
        return false;
    }

    if (nxt_list_is_empty(&semaphore->wait_list))
    {
        return false;
    }

    /*
     * Remove the first waiting task.
     *
     * The wait_node is embedded inside the TCB, therefore no
     * additional memory allocation is required.
     */
    node = nxt_list_pop_front(&semaphore->wait_list);

    if (node == NULL)
    {
        return false;
    }

    /*
     * Recover the TCB from its embedded wait node.
     *
     * This requires wait_node to be a member of nxt_tcb_t.
     */
    nxt_tcb_t *task =
        (nxt_tcb_t *)((uint8_t *)node -
                      offsetof(nxt_tcb_t, wait_node));

    /*
     * The task is no longer waiting on this semaphore.
     */
    task->wait_object = NULL;

    /*
     * Mark the wait operation as successful.
     */
    task->wait_result = NXT_KERNEL_OK;

    task->wait_state = NXT_WAIT_STATE_IDLE;
    nxt_timeout_remove(&task->timeout);
    task->timeout.owner = NULL;
    task->timeout.callback = NULL;
    nxt_scheduler_ready_task(task);
    nxt_scheduler_schedule();

    return true;
}


/*
 * Complete a finite wait when no give has transferred a token.
 * The timeout manager calls this with the kernel critical section held.
 */
static void nxt_semaphore_timeout(nxt_timeout_t *timeout)
{
    nxt_tcb_t *task = timeout->owner;
    nxt_semaphore_t *semaphore = task->wait_object;

    nxt_list_remove(&semaphore->wait_list, &task->wait_node);
    task->wait_result = NXT_KERNEL_TIMEOUT;
    task->wait_state = NXT_WAIT_STATE_IDLE;
    task->wait_object = NULL;
    timeout->owner = NULL;
    timeout->callback = NULL;
    nxt_scheduler_ready_task(task);
    nxt_scheduler_schedule();
}

/* ============================================================================
 * INITIALIZATION
 * ============================================================================
 */

/*
 * @brief Initialize a semaphore.
 *
 * The semaphore can be configured as either binary or counting.
 *
 * For a binary semaphore:
 *
 *      max_count = 1
 *
 * For a counting semaphore:
 *
 *      max_count > 1
 *
 * @param semaphore Semaphore object.
 * @param initial_count Initial semaphore count.
 * @param max_count Maximum semaphore count.
 * @param privilege Object privilege.
 * @param permission Object permission mask.
 * @param flags Object flags.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_init(
    nxt_semaphore_t *semaphore,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags)
{
    nxt_kernel_status_t status;

    if (semaphore == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    /*
     * A semaphore must have a valid maximum count.
     */
    if (max_count == 0U)
    {
        return NXT_KERNEL_INVALID_PARAM;
    }

    /*
     * Initial count cannot exceed maximum count.
     */
    if (initial_count > max_count)
    {
        return NXT_KERNEL_INVALID_PARAM;
    }

    /*
     * Initialize the object header.
     *
     * nxt_object_init() assigns:
     *      - magic
     *      - object type
     *      - flags
     *      - unique ID
     *      - permissions
     * The helper does not initialize registry linkage or register the object.
     */
    status = nxt_object_init(
        &semaphore->object,
        NXT_OBJECT_SEMAPHORE,
        privilege,
        permission,
        flags);

    if (status != NXT_KERNEL_OK)
    {
        return status;
    }

    /*
     * Initialize semaphore state.
     */
    semaphore->count     = initial_count;
    semaphore->max_count = max_count;

    /*
     * Initialize the wait queue.
     */
    nxt_list_init(&semaphore->wait_list);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_SEMAPHORE_CREATE,
        &semaphore->object,
        initial_count,
        max_count);

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * BINARY SEMAPHORE INITIALIZATION
 * ============================================================================
 */

/**
 * @brief Initialize a binary semaphore.
 *
 * A binary semaphore can contain only:
 *
 *      0 -> unavailable
 *      1 -> available
 *
 * @param[out] semaphore    Semaphore object to initialize.
 * @param[in]  initial_state true for one available token; false for zero.
 * @param[in]  privilege    Object privilege metadata.
 * @param[in]  permission   Object permission mask.
 * @param[in]  flags        Object flags.
 *
 * @return Status returned by nxt_semaphore_init() with max_count equal to one.
 * @note This public definition is not declared in nxt_semaphore.h.
 */
nxt_kernel_status_t nxt_binary_semaphore_init(
    nxt_semaphore_t *semaphore,
    bool initial_state,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags)
{
    return nxt_semaphore_init(
        semaphore,
        initial_state ? 1U : 0U,
        1U,
        privilege,
        permission,
        flags);
}


/* ============================================================================
 * TAKE
 * ============================================================================
 */

/*
 * @brief Take a semaphore.
 *
 * Behavior:
 *
 *      count > 0
 *          Decrement count and return immediately.
 *
 *      count == 0 + NXT_NO_WAIT
 *          Return timeout/resource-unavailable status immediately.
 *
 *      count == 0 + timeout
 *          Block the current task until the semaphore becomes available
 *          or the timeout expires.
 *
 *      count == 0 + NXT_WAIT_FOREVER
 *          Block until the semaphore becomes available.
 *
 * @param semaphore Semaphore object.
 * @param timeout Timeout in ticks.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_take(
    nxt_semaphore_t *semaphore,
    uint32_t timeout)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status = nxt_semaphore_validate(semaphore);
    if (status != NXT_KERNEL_OK)
    {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    /* Consume an available token without enrolling a waiter. */
    if (semaphore->count > 0U)
    {
        semaphore->count--;
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_SEMAPHORE_TAKE,
            &semaphore->object,
            NXT_KERNEL_OK,
            semaphore->count);
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_OK;
    }

    if (timeout == NXT_NO_WAIT)
    {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_SEMAPHORE_TAKE,
            &semaphore->object,
            NXT_KERNEL_TIMEOUT,
            semaphore->count);
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_TIMEOUT;
    }

    if (timeout != NXT_WAIT_FOREVER && timeout > INT32_MAX)
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    nxt_tcb_t *current_task = nxt_scheduler_get_current();
    if (current_task == NULL || current_task->state != NXT_TASK_RUNNING ||
        irq_state != 0U || nxt_port_is_in_isr())
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    /* Publish the waiter and remove it from the ready queue atomically. */
    current_task->wait_object = semaphore;
    current_task->wait_result = NXT_KERNEL_TIMEOUT;
    current_task->wait_state = NXT_WAIT_STATE_SEMAPHORE_WAITING;
    nxt_list_push_back(&semaphore->wait_list, &current_task->wait_node);

    if (timeout != NXT_WAIT_FOREVER)
    {
        current_task->timeout.owner = current_task;
        current_task->timeout.callback = nxt_semaphore_timeout;
        nxt_timeout_insert(&current_task->timeout, timeout);
    }

    nxt_scheduler_block_current();
    nxt_kernel_exit_critical(irq_state);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_SEMAPHORE_TAKE,
        &semaphore->object,
        current_task->wait_result,
        semaphore->count);

    return current_task->wait_result;
}


/* ============================================================================
 * GIVE
 * ============================================================================
 */

/*
 * @brief Give a semaphore.
 *
 * If tasks are waiting:
 *
 *      Wake exactly one task.
 *
 * If nobody is waiting:
 *
 *      Increment semaphore count.
 *
 * This behavior prevents the semaphore count from being incremented
 * when a waiting task can consume the signal directly.
 *
 * @param semaphore Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_give(
    nxt_semaphore_t *semaphore)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status;

    status = nxt_semaphore_validate(semaphore);

    if (status != NXT_KERNEL_OK)
    {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    /* A waiting task consumes the token directly. */
    if (nxt_semaphore_wake_one(semaphore))
    {
        status = NXT_KERNEL_OK;
    }
    else if (semaphore->count == semaphore->max_count)
    {
        status = NXT_KERNEL_ERR;
    }
    else
    {
        semaphore->count++;
        status = NXT_KERNEL_OK;
    }

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_SEMAPHORE_GIVE,
        &semaphore->object,
        status,
        semaphore->count);

    nxt_kernel_exit_critical(irq_state);
    return status;
}


/* ============================================================================
 * RESET
 * ============================================================================
 */

/*
 * @brief Reset semaphore count.
 *
 * This operation sets the semaphore count to zero.
 *
 * Existing waiters are not automatically removed.
 *
 * @param semaphore Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_reset(
    nxt_semaphore_t *semaphore)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status;

    status = nxt_semaphore_validate(semaphore);

    if (status != NXT_KERNEL_OK)
    {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    semaphore->count = 0U;
    NXTRACE_EVENT(
        NXT_TRACE_EVENT_SEMAPHORE_RESET,
        &semaphore->object,
        NXT_KERNEL_OK,
        semaphore->count);
    nxt_kernel_exit_critical(irq_state);

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * GET COUNT
 * ============================================================================
 */

/*
 * @brief Get current semaphore count.
 *
 * @param semaphore Semaphore object.
 * @param count_out Pointer receiving current count.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_get_count(
    const nxt_semaphore_t *semaphore,
    uint32_t *count_out)
{
    nxt_kernel_status_t status;

    if (count_out == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    status = nxt_semaphore_validate(semaphore);

    if (status != NXT_KERNEL_OK)
    {
        return status;
    }

    *count_out = semaphore->count;

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * GET MAX COUNT
 * ============================================================================
 */

/*
 * @brief Get maximum semaphore count.
 *
 * @param semaphore Semaphore object.
 * @param max_count_out Pointer receiving maximum count.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_get_max_count(
    const nxt_semaphore_t *semaphore,
    uint32_t *max_count_out)
{
    nxt_kernel_status_t status;

    if (max_count_out == NULL)
    {
        return NXT_KERNEL_NULL_PTR;
    }

    status = nxt_semaphore_validate(semaphore);

    if (status != NXT_KERNEL_OK)
    {
        return status;
    }

    *max_count_out = semaphore->max_count;

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * WAITING TASK COUNT
 * ============================================================================
 */

/**
 * @brief Get number of tasks currently waiting on semaphore.
 *
 * @param[in] semaphore Semaphore object to query.
 *
 * @return Current wait-list size, or 0U when validation fails.
 * @warning The returned value is unsynchronized and does not distinguish an
 * invalid semaphore from an empty wait list.
 */
uint32_t nxt_semaphore_get_waiter_count(
    const nxt_semaphore_t *semaphore)
{
    if (nxt_semaphore_validate(semaphore) != NXT_KERNEL_OK)
    {
        return 0U;
    }

    return semaphore->wait_list.size;
}


/* ============================================================================
 * DESTROY
 * ============================================================================
 */

/*
 * @brief Destroy semaphore.
 *
 * A semaphore should normally be destroyed only when no tasks are
 * waiting on it.
 *
 * @param semaphore Semaphore object.
 *
 * @return Kernel status.
 */
nxt_kernel_status_t nxt_semaphore_destroy(
    nxt_semaphore_t *semaphore)
{
    uint32_t irq_state = nxt_kernel_enter_critical();
    nxt_kernel_status_t status;

    status = nxt_semaphore_validate(semaphore);

    if (status != NXT_KERNEL_OK)
    {
        nxt_kernel_exit_critical(irq_state);
        return status;
    }

    /*
     * Do not destroy an object that still has waiting tasks.
     *
     * Otherwise those tasks would contain wait_object pointing to
     * an invalid semaphore.
     */
    if (!nxt_list_is_empty(&semaphore->wait_list))
    {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_BUSY;
    }

    /*
     * Object destruction also removes the object from the central
     * object registry.
     */
    nxt_object_header_t trace_object = semaphore->object;
    status = nxt_object_destroy(&semaphore->object);
    if (status == NXT_KERNEL_OK)
    {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_SEMAPHORE_DESTROY,
            &trace_object,
            status,
            0U);
    }
    nxt_kernel_exit_critical(irq_state);
    return status;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
