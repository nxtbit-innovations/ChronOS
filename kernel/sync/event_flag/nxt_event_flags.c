/******************************************************************************
 * @file    nxt_event_flags.c
 * @author  NxtCore-SRT
 * @brief   Kernel event flags implementation.
 *
 * Features:
 *  - Event flag initialization
 *  - Set/Clear flags
 *  - WAIT ANY / WAIT ALL
 *  - Blocking
 *  - Timeout support
 *  - Task wakeup
 *
 * Future:
 *  - Priority ordered wakeup
 *  - User mode event flags
 ******************************************************************************/

#include "nxt_event_flags.h"

#include "nxt_scheduler.h"
#include "nxt_object.h"
#include "nxt_api_section.h"
#include "nxt_kernel.h"
#include "nxt_trace.h"


/* ============================================================================
 * INTERNAL VALIDATION
 * ==========================================================================*/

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
}



/* ============================================================================
 * INITIALIZE
 * ==========================================================================*/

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
                NXT_KERNEL_OK;

        nxt_event_flags_clear_wait_state(task);

        nxt_scheduler_ready_task(task);
    }

    /* Invalidate object */
    event->obj_header.magic = 0;

    status = nxt_object_unregister(&event->obj_header);
    if (status != NXT_KERNEL_OK) {
        return status;
    }

    nxt_kernel_exit_critical(
            irq_state);

    return NXT_KERNEL_OK;
}


/* ============================================================================
 * SET FLAGS
 * ==========================================================================*/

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
                NXT_TRACE_EVENT_EVENT_FLAGS_SET,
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

    if(requested == 0) {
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


    nxt_kernel_exit_critical(irq_state);

    nxt_scheduler_block_current();

    return current->wait_result;
}
