/******************************************************************************
 * @file    nxt_event_flags.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements kernel event-flags synchronization and timeout wakeup.
 *
 * @details
 * Maintains each object's bit mask and FIFO waiter list. Wait metadata is held
 * in the blocked task's TCB, while its embedded timeout object removes the task
 * from the event wait list and returns it to the scheduler on expiration.
 *
 * @note
 * Set, clear, wait-list mutation, and timeout processing use kernel critical
 * sections. Reading the current flags does not take that lock.
 *
 * @note Object deletion completes pending waits with NXT_KERNEL_INVALID_OBJECT.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_event_flags.h"

#include "nxt_scheduler.h"
#include "nxt_object.h"
#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_trace_internal.h"


/* ============================================================================
 * INTERNAL VALIDATION
 * ==========================================================================*/

/**
 * @brief Performs the local magic and type checks used by this subsystem.
 * @param[in] event Object to validate.
 * @retval true Pointer is non-NULL with matching magic and event-flags type.
 * @retval false Any validation condition fails.
 * @note Deleted flags and registry membership are not checked.
 */
static bool nxt_event_flags_validate(
        nxt_event_flags_t *event)
{
    if (event == NULL) {
        return false;
    }

    if (event->obj_header.magic != NXT_OBJECT_MAGIC) {
        return false;
    }

    if (event->obj_header.type != NXT_OBJECT_EVENT_FLAGS) {
        return false;
    }

    return true;
}


/* ============================================================================
 * INTERNAL HELPERS
 * ==========================================================================*/

/**
 * @brief Evaluates requested bits against the current event mask.
 * @param[in] current Currently set bits.
 * @param[in] requested Bits required by the waiter.
 * @param[in] option Wait option bit mask.
 * @retval true All requested bits match when WAIT_ALL is present, or at least
 *              one requested bit matches otherwise.
 * @retval false The selected condition is not satisfied.
 */
static bool nxt_event_flags_condition_match(
        uint32_t current,
        uint32_t requested,
        uint32_t option)
{
    if (option & NXT_EVENT_WAIT_ALL) {
        return ((current & requested) == requested);
    }

    /* Default WAIT ANY */
    return ((current & requested) != 0U);
}


/**
 * @brief Removes object-specific wait ownership from a TCB.
 * @param[in,out] tcb Task to mark idle; NULL is ignored.
 * @note Result, requested bits, options, matched value, timeout fields, and
 *       pending syscall are intentionally left unchanged.
 */
static void nxt_event_flags_clear_wait_state(
        nxt_tcb_t *tcb)
{
    if (tcb == NULL) {
        return;
    }

    tcb->wait_state  = NXT_WAIT_STATE_IDLE;
    tcb->wait_object = NULL;
}


/* ============================================================================
 * TIMEOUT CALLBACK
 * ==========================================================================*/

/**
 * @brief Completes an expired event wait and readies its owner task.
 * @param[in,out] timeout Embedded timeout whose owner must be the waiting TCB.
 *
 * Removes the TCB from the event wait list, publishes NXT_KERNEL_TIMEOUT to the
 * TCB and pending syscall, clears timeout ownership/callback, and makes the
 * task READY. Invalid or stale callback state is ignored.
 */
NXT_SECTION_KERNEL
static void nxt_event_flags_timeout_cb(
        nxt_timeout_t *timeout)
{
    nxt_tcb_t *tcb;
    nxt_event_flags_t *event;

    if (timeout == NULL) {
        return;
    }

    tcb = (nxt_tcb_t *)timeout->owner;
    if (tcb == NULL) {
        return;
    }

    event = (nxt_event_flags_t *)tcb->wait_object;
    if (event == NULL) {
        return;
    }

    if (tcb->wait_state !=
        NXT_WAIT_STATE_EVENT_FLAGS_WAITING) {
        return;
    }

    /*
     * Remove from event wait list
     */
    nxt_list_remove(
            &event->wait_list,
            &tcb->wait_node);


    /*
     * Return timeout result
     */
    tcb->wait_result = NXT_KERNEL_TIMEOUT;

    if (tcb->pending_syscall != NULL)
    {
        tcb->pending_syscall->ret = NXT_KERNEL_TIMEOUT;
        tcb->pending_syscall->state = NXT_SYSCALL_STATE_DONE;
        tcb->pending_syscall = NULL;
    }


    NXTRACE_EVENT(
        NXT_TRACE_EVENT_EVENT_FLAGS_TIMEOUT,
        &event->obj_header,
        tcb->obj_header.id,
        NXT_KERNEL_TIMEOUT
    );

    nxt_event_flags_clear_wait_state(tcb);

    timeout->owner = NULL;
    timeout->callback = NULL;

    nxt_scheduler_ready_task(tcb);
    nxt_scheduler_schedule();
}


/* ============================================================================
 * INITIALIZE
 * ==========================================================================*/

/* Initialize object metadata, default options, waiter list, and registration. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_init(
        nxt_event_flags_t *event)
{
    nxt_kernel_status_t status;


    if (event == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    status = nxt_object_init(
            &event->obj_header,
            NXT_OBJECT_EVENT_FLAGS,
            NXT_PRIV_KERNEL,
            NXT_PERM_NONE,
            NXT_OBJECT_FLAG_KERNEL |
            NXT_OBJECT_FLAG_STATIC);


    if (status != NXT_KERNEL_OK) {
        return status;
    }

    nxt_tcb_t *creator = nxt_scheduler_get_current();
    if (creator != NULL) {
        status = nxt_object_set_owner(&event->obj_header, creator);
        if (status != NXT_KERNEL_OK) {
            return status;
        }
    }


    event->flags = 0U;
    event->options =
            NXT_EVENT_WAIT_ANY |
            NXT_EVENT_AUTO_CLEAR |
            NXT_EVENT_WAKE_ONE;

    nxt_list_init(
            &event->wait_list);

    status = nxt_object_register(&event->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * DELETE EVENT FLAGS
 * ==========================================================================*/
/* Cancel pending waits, invalidate magic, and unregister the object. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_delete(
        nxt_event_flags_t *event)
{
    nxt_tcb_t *task;
    nxt_list_node_t *node;
    nxt_kernel_status_t status;

    if (!nxt_event_flags_validate(event)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    uint32_t irq_state = nxt_kernel_enter_critical();

    /* Wake all waiting tasks */
    while (!nxt_list_is_empty(&event->wait_list)) {
        node = event->wait_list.head;

        task = NXT_CONTAINER_OF(
                    node,
                    nxt_tcb_t,
                    wait_node);

        nxt_list_remove(
                &event->wait_list,
                &task->wait_node);

        nxt_timeout_remove(
                &task->timeout);

        task->wait_result =
                NXT_KERNEL_INVALID_OBJECT;

        nxt_event_flags_clear_wait_state(task);

        nxt_scheduler_ready_task(task);
    }

    /* Invalidate object */
    event->obj_header.magic = 0;

    status = nxt_object_unregister(&event->obj_header);

    nxt_kernel_exit_critical(irq_state);
    nxt_scheduler_schedule();

    return status;
}


/* ============================================================================
 * SET FLAGS
 * ==========================================================================*/

/* Publish bits, satisfy eligible FIFO waiters, then reconsider scheduling. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    nxt_list_node_t *node;
    nxt_list_node_t *next;


    if (!nxt_event_flags_validate(event)) {
        return NXT_KERNEL_BAD_OBJECT;
    }


    uint32_t irq_state =
            nxt_kernel_enter_critical();


    event->flags |= flags;


    /*
     * Check waiting tasks
     */
    node = event->wait_list.head;

    while(node != NULL)
    {
        next = node->next;

        nxt_tcb_t *tcb =
            NXT_CONTAINER_OF(
                    node,
                    nxt_tcb_t,
                    wait_node);


        if (nxt_event_flags_condition_match(
                event->flags,
                tcb->wait_flags,
                tcb->wait_option))
        {

            tcb->wait_value =
                    event->flags &
                    tcb->wait_flags;


            if (tcb->wait_option &
                    NXT_EVENT_AUTO_CLEAR) {
                event->flags &=
                    ~tcb->wait_value;
            }


            nxt_list_remove(
                    &event->wait_list,
                    &tcb->wait_node);


            nxt_timeout_remove(
                    &tcb->timeout);


            tcb->wait_result =
                    NXT_KERNEL_OK;


            nxt_event_flags_clear_wait_state(
                    tcb);


            NXTRACE_EVENT(
                NXT_TRACE_EVENT_EVENT_FLAGS_WAKE,
                &event->obj_header,
                tcb->obj_header.id,
                tcb->wait_value);


            nxt_scheduler_ready_task(tcb);

            if(event->options &
                    NXT_EVENT_WAKE_ONE)  {
                break;
            }
        }

        node = next;
    }


    nxt_kernel_exit_critical(irq_state);

    nxt_scheduler_schedule();

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * CLEAR FLAGS
 * ==========================================================================*/

/* Clear selected bits while interrupts are masked. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_clear(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    if (!nxt_event_flags_validate(event)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    uint32_t irq_state = nxt_kernel_enter_critical();

    event->flags &= ~flags;

    nxt_kernel_exit_critical( irq_state);

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * GET FLAGS
 * ==========================================================================*/

/* Copy the current bit mask without taking the module's critical section. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_get(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t *flags)
{
    if (!nxt_event_flags_validate(event)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    if(flags == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    *flags = event->flags;

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * WAIT FLAGS
 * ==========================================================================*/

/* Resolve immediately or enqueue the current task and block until completion. */
NXT_SECTION_KERNEL
nxt_kernel_status_t __nxt_internal_event_flags_wait(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t requested,
        uint32_t option,
        uint32_t timeout)
{
    nxt_tcb_t *current;


    if (!nxt_event_flags_validate(event)) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    uint32_t allowed_options = NXT_EVENT_WAIT_ANY | NXT_EVENT_WAIT_ALL |
        NXT_EVENT_AUTO_CLEAR | NXT_EVENT_NO_CLEAR;
    if (requested == 0U || (option & ~allowed_options) != 0U ||
        (option & (NXT_EVENT_WAIT_ANY | NXT_EVENT_WAIT_ALL)) ==
            (NXT_EVENT_WAIT_ANY | NXT_EVENT_WAIT_ALL) ||
        (option & (NXT_EVENT_AUTO_CLEAR | NXT_EVENT_NO_CLEAR)) ==
            (NXT_EVENT_AUTO_CLEAR | NXT_EVENT_NO_CLEAR)) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    current = nxt_scheduler_get_current();
    if(current == NULL) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }


    uint32_t irq_state =
            nxt_kernel_enter_critical();


    /*
     * Event already happened
     */
    if(nxt_event_flags_condition_match(
            event->flags,
            requested,
            option))
    {

        current->wait_value =
                event->flags &
                requested;


        if(option &
                NXT_EVENT_AUTO_CLEAR) {
            event->flags &=
                ~current->wait_value;
        }


        nxt_kernel_exit_critical(
                irq_state);


        return NXT_KERNEL_OK;
    }

    if (timeout != NXT_WAIT_FOREVER && timeout > INT32_MAX) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_INVALID_PARAM;
    }

    /* An unsatisfied poll leaves the task on its ready queue. */
    if (timeout == NXT_NO_WAIT) {
        nxt_kernel_exit_critical(irq_state);
        return NXT_KERNEL_TIMEOUT;
    }

    /*
     * Prepare blocking
     */
    current->wait_object =
            event;

    current->wait_state =
            NXT_WAIT_STATE_EVENT_FLAGS_WAITING;

    current->wait_flags =
            requested;

    current->wait_option =
            option;

    current->wait_result =
            NXT_KERNEL_SYSBLOCK;

    nxt_list_push_back(
            &event->wait_list,
            &current->wait_node);

    /*
     * Setup timeout
     */

    if(timeout != NXT_WAIT_FOREVER)
    {
        current->timeout.owner =
                current;

        current->timeout.callback =
                nxt_event_flags_timeout_cb;


        nxt_timeout_insert(
                &current->timeout,
                timeout);
    }

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_EVENT_FLAGS_WAIT,
        &event->obj_header,
        requested,
        current->obj_header.id);

    nxt_scheduler_block_current();
    nxt_kernel_exit_critical(irq_state);
    return current->wait_result;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
