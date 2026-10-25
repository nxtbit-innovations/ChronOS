/******************************************************************************
 * @file    nxt_scheduler.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Core scheduler implementation.
 *
 * @details
 * This file implements the kernel scheduler state machine, ready queues,
 * task state transitions, delay handling, and context-switch requests.
 *
 * Running tasks remain linked in their READY queues. Scheduling publishes the
 * outgoing and incoming TCBs for PendSV only after stack checks, CPU accounting,
 * task-state updates, and trace emission complete inside a kernel critical
 * section.
 *
 * @note
 * Task selection is delegated to nxt_scheduler_policy.c. Higher numeric values
 * represent higher priorities, and delayed expiry uses wrap-aware subtraction.
 *
 * @warning
 * Most list-transition entry points assume serialized kernel execution, valid
 * priorities, and correct intrusive-list membership. They do not independently
 * validate those invariants.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_idle_task.h"
#include "nxt_scheduler.h"
#include "nxt_scheduler_policy.h"

#include "nxt_priority.h"
#include "nxt_tcb.h"
#include "nxt_list.h"
#include "nxt_config.h"

#include "nxt_port.h"
#include "nxt_stack.h"
#include "nxt_panic.h"
#include "nxt_trace.h"

#include <stddef.h>
#include <string.h>

/* ============================================================================
 * Private Definitions
 * ========================================================================== */

/**
 * @brief Set a priority in the READY bitmap.
 *
 * @param[in] priority
 *     Priority to mark as READY.
 */
#define NXT_SCHEDULER_READY_SET(priority)                         \
    (g_scheduler.ready_bitmap |= (1U << (priority)))


/**
 * @brief Clear a priority from the READY bitmap.
 *
 * @param[in] priority
 *     Priority to clear.
 */
#define NXT_SCHEDULER_READY_CLEAR(priority)                       \
    (g_scheduler.ready_bitmap &= ~(1U << (priority)))


/**
 * @brief Check whether a priority contains READY tasks.
 *
 * @param[in] priority
 *     Priority to check.
 *
 * @return Nonzero when the corresponding READY bitmap bit is set.
 * @warning @p priority must be less than 32.
 */
#define NXT_SCHEDULER_READY_CHECK(priority)                       \
    (g_scheduler.ready_bitmap & (1U << (priority)))


/* ============================================================================
 * Private Variables
 * ========================================================================== */

/**
 * @brief Global scheduler control block.
 *
 * NxtCore-SRT currently uses a single scheduler instance.
 *
 * Future SMP implementations can replace this with one scheduler instance
 * per CPU.
 */
static nxt_scheduler_control_t g_scheduler;


/**
 * @brief Outgoing/current task pointer consumed by assembly context switching.
 *
 * During PendSV entry this represents the task being switched out. PendSV then
 * replaces it with nxt_next_tcb.
 */
nxt_tcb_t volatile *nxt_current_tcb = NULL;


/**
 * @brief Incoming task pointer consumed by assembly context switching.
 *
 * During a context switch this represents the task being switched in.
 */
nxt_tcb_t volatile *nxt_next_tcb = NULL;

/* ============================================================================
 * Private Function Declarations
 * ========================================================================== */

/*
 * @brief Determine whether any READY task exists.
 *
 * @return
 *     true if at least one READY priority exists.
 */
static bool
nxt_scheduler_has_ready_tasks(void);


/*
 * @brief Find the highest READY priority.
 *
 * @return
 *     Highest READY priority.
 *
 * @retval -1
 *     No READY task exists.
 */
static int32_t
nxt_scheduler_highest_ready_priority(void);


/*
 * @brief Insert a task into its READY queue.
 *
 * @param[in] tcb
 *     Task to insert.
 */
static void
nxt_scheduler_ready_insert(nxt_tcb_t *tcb);


/*
 * @brief Remove a task from its READY queue.
 *
 * @param[in] tcb
 *     Task to remove.
 */
static void
nxt_scheduler_ready_remove(nxt_tcb_t *tcb);


/*
 * @brief Insert a task into the delayed list.
 *
 * @param[in] tcb
 *     Task to insert.
 */
static void
nxt_scheduler_delay_insert(nxt_tcb_t *tcb);


/*
 * @brief Remove a task from the delayed list.
 *
 * @param[in] tcb
 *     Task to remove.
 */
static void
nxt_scheduler_delay_remove(nxt_tcb_t *tcb);


/*
 * @brief Insert a task into the suspended list.
 *
 * @param[in] tcb
 *     Task to insert.
 */
static void
nxt_scheduler_suspend_insert(nxt_tcb_t *tcb);


/*
 * @brief Remove a task from the suspended list.
 *
 * @param[in] tcb
 *     Task to remove.
 */
static void
nxt_scheduler_suspend_remove(nxt_tcb_t *tcb);


/* ============================================================================
 * Scheduler Lifecycle
 * ========================================================================== */

/*
 * @brief Initialize the scheduler.
 *
 * Initializes the scheduler control block, task queues, READY bitmap,
 * scheduler state, architecture-visible task pointers, and the selected
 * scheduling policy.
 *
 * @note timeout_list is only zeroed by memset; no explicit list initialization
 * is performed because the current scheduler does not use it.
 */
void
nxt_scheduler_init(void)
{
    nxt_kernel_status_t status;

    memset(&g_scheduler,0,sizeof(g_scheduler));

    /* Initialize ready queues. */
    for (uint32_t priority = 0; priority < NXT_MAX_PRIORITY; priority++) {
        nxt_list_init(&g_scheduler.ready_list[priority]);
    }

     /* Initialize delayed and suspended lists */
    nxt_list_init(&g_scheduler.delayed_list);
    nxt_list_init(&g_scheduler.suspended_list);

    /* Initialize scheduler state */
    g_scheduler.state        = NXT_SCHEDULER_INITIALIZED;
    g_scheduler.ready_bitmap = 0u;
    g_scheduler.next_tcb     = NULL;
    g_scheduler.current_tcb  = NULL;
    g_scheduler.idle_tcb     = NULL;

    /* Initialize architecture-visible task pointers */
    nxt_current_tcb = NULL;
    nxt_next_tcb    = NULL;

    /* Initialize the configured scheduling policy. */
    nxt_scheduler_policy_init();

    status = nxt_idle_task_create();

    if (status != NXT_KERNEL_OK)
        return;

    /*
     * Scheduler owns the relationship between
     * the scheduler and the Idle task.
     */
    g_scheduler.idle_tcb = nxt_idle_task_get_tcb();

}

/*
 * @brief Start the scheduler.
 *
 * Selects the first runnable task using the configured scheduler policy.
 *
 * If no READY task exists, selection fails, or the idle fallback is NULL, the
 * scheduler remains INITIALIZED and no task is published. idle_tcb is not
 * assigned by the current implementation, so normal startup depends on a task
 * already being present in a READY list.
 */
void
nxt_scheduler_start(void)
{
    nxt_tcb_t *selected = NULL;

    if (!nxt_scheduler_has_ready_tasks())
        return;
    
    /* Let scheduling policy decide. */
    selected = nxt_scheduler_policy_select_next();

    if(selected == NULL) {
        /* No task available. Idle task should run. */
        selected = g_scheduler.idle_tcb;

        if(selected == NULL)
            return;
    }

    selected->state         = NXT_TASK_RUNNING;
    g_scheduler.current_tcb = selected;
    g_scheduler.next_tcb    = NULL;
    g_scheduler.state       = NXT_SCHEDULER_RUNNING;

    nxt_current_tcb = selected;
    nxt_next_tcb    = selected;

    nxt_cpu_stats_task_switch_in(selected);
    
    // nxt_debug_event(
    //     NXT_EVT_SCHEDULER_START,
    //     (uint32_t)selected,
    //     0
    // );
}

/* ============================================================================
 * Scheduler State
 * ========================================================================== */

/*
 * @brief Get the currently running task.
 *
 * @return
 *     Pointer to the currently running TCB.
 *
 * @retval NULL
 *     No task is currently running.
 */
nxt_tcb_t *
nxt_scheduler_get_current(void)
{
    return g_scheduler.current_tcb;
}


/*
 * @brief Determine whether the scheduler is running.
 *
 * @return
 *     true if the scheduler is in the RUNNING state.
 */
bool
nxt_scheduler_is_running(void)
{
    return (g_scheduler.state == NXT_SCHEDULER_RUNNING);
}

/* ============================================================================
 * Time Slice Management
 * ========================================================================== */

/*
 * @brief Update the current task time slice.
 *
 * Decrements the current task's remaining time slice. When the time slice
 * expires, the task's quota is reloaded and the scheduling policy is notified.
 *
 * The policy determines whether the expiration causes a task rotation.
 */
void
nxt_scheduler_update_time_slice(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    if (current == NULL)
        return;

    /* No time slicing required. Example: Fixed priority scheduler */
    if(current->time_quota == 0)
        return;

    /* Decrement the time_slice value */
    if(current->time_slice > 0)
        current->time_slice--;

    if (current->time_slice != 0U)
    {
        return;
    }

    /* Reload the task's time slice */
    current->time_slice = current->time_quota;

    /*
     * The policy decides what happens when the time slice expires.
     *
     * For Priority-RR this rotates the current task to the tail of its
     * priority queue.
     */
    nxt_scheduler_policy_time_slice_expired();

    /* Select the task according to the new queue state */
    nxt_scheduler_schedule();
}

/**
 * @brief Commit a pending context switch and select the next task to run.
 *
 * Finalizes the outgoing task's scheduler state after its CPU context has
 * been saved by the PendSV handler, updates stack-usage information, checks
 * for stack overflow, and returns a still-running task to the READY state
 * when appropriate. Selects the next runnable task using the active
 * scheduling policy, updates task-switch statistics and trace events when
 * the selected task changes, and synchronizes the scheduler's current-task
 * references with the selected task.
 *
 * @return Pointer to the TCB of the task selected to run next.
 *
 * @note Must be called from the PendSV handler after the outgoing task's
 *       software-saved context and stack pointer have been stored.
 * @note Scheduler state transitions and task selection are performed
 *       within a kernel critical section.
 *
 * @warning Invokes the kernel panic handler if the outgoing task's stack
 *          overflows or no runnable task is available.
 * @warning The selected task must have a valid saved stack pointer and
 *          a context compatible with the architecture's restore sequence.
 */
nxt_tcb_t *
nxt_scheduler_pendsv_commit(void)
{
    uint32_t irq_state;
    nxt_tcb_t *prev;
    nxt_tcb_t *next;

    irq_state = nxt_kernel_enter_critical();

    /* The outgoing task's context has already been saved. */
    prev = nxt_current_tcb;

    if (prev != NULL) {
        nxt_stack_update_usage(prev);

        if (nxt_stack_check_overflow(prev) != NXT_KERNEL_OK) {
            NXT_KERNEL_PANIC(
                NXT_PANIC_STACK_OVERFLOW,
                "Stack Overflow"
            );
        }

        /*
         * If the outgoing task is still RUNNING, it remains runnable.
         * Reinsert it using your scheduler's ready-queue API before
         * marking it READY. Blocked/deleted tasks must not be requeued.
         */
        if (prev->state == NXT_TASK_RUNNING) {
            /*
             * INSERT EXISTING READY-QUEUE REINSERTION HERE.
             *
             * The exact function depends on your ready-queue API.
             * Do not simply set READY if the task must be linked
             * into a ready queue.
             */
            prev->state = NXT_TASK_READY;
        }
    }

    /*
     * Select the next task using the active scheduling policy.
     * The policy must respect ready-queue membership and task state.
     */
    next = nxt_scheduler_policy_select_next();

    if (next == NULL) {
        nxt_kernel_exit_critical(irq_state);

        NXT_KERNEL_PANIC(
            NXT_PANIC_SCHEDULER_ERROR,
            "No runnable task or idle task"
        );
    }

    if (next != prev) {
        if (prev != NULL)
            nxt_cpu_stats_task_switch_out(prev);

        nxt_cpu_stats_task_switch_in(next);

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_TASK_SWITCH,
            &next->obj_header,
            prev != NULL ? prev->obj_header.id : 0U,
            next->obj_header.id
        );
    }

    next->state = NXT_TASK_RUNNING;

    /* Keep the C scheduler and assembly state synchronized. */
    g_scheduler.current_tcb = next;
    g_scheduler.next_tcb = NULL;
    nxt_current_tcb = next;

    nxt_kernel_exit_critical(irq_state);

    return next;
}


/* ============================================================================
 * Scheduler Execution
 * ========================================================================== */

/*
 * @brief Perform task scheduling.
 *
 * Selects the next task using the configured scheduling policy and, when
 * required, performs the scheduler-side portion of a context switch.
 *
 * The architecture-specific context switch is requested after leaving the
 * scheduler critical section. No switch occurs for NULL or unchanged selection.
 */
void
nxt_scheduler_schedule(void)
{
#if 0
    uint32_t irq_state;
    nxt_tcb_t *prev;
    nxt_tcb_t *next;

    irq_state = nxt_kernel_enter_critical();

    prev = g_scheduler.current_tcb;
    next = nxt_scheduler_policy_select_next();

    /* No runnable task was selected, or the current task remains selected */
    if (!next || next == prev){
        nxt_kernel_exit_critical(irq_state);
        return;
    }

    /* Process the task being switched out. */
    if (prev != NULL){
        /* Update stack usage statistics */
        nxt_stack_update_usage(prev);

        /* Check stack corruption */
        if (nxt_stack_check_overflow(prev) != NXT_KERNEL_OK)
            NXT_KERNEL_PANIC(NXT_PANIC_STACK_OVERFLOW, "Stack Overflow");

        /* CPU statistics */
        nxt_cpu_stats_task_switch_out(prev);

        /* Running task returns to READY. */
        if (prev->state == NXT_TASK_RUNNING)
            prev->state = NXT_TASK_READY;
    }
    
    /* Activate next task */
    next->state = NXT_TASK_RUNNING;

    nxt_cpu_stats_task_switch_in(next);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_SWITCH,
        &next->obj_header,
        prev ? prev->obj_header.id : 0,
        next->obj_header.id
    );

    /*
     * The architecture layer uses these pointers to perform the actual
     * context switch.
     */
    nxt_current_tcb = prev;
    nxt_next_tcb    = next;

    g_scheduler.current_tcb = next;
    g_scheduler.next_tcb = NULL;

    nxt_kernel_exit_critical(irq_state);
#endif

    /* Trigger the architecture-specific context switch. */
    nxt_trigger_context_switch();
}

/* ============================================================================
 * Private Scheduler Queries
 * ========================================================================== */

/**
 * @brief Determine whether any READY task exists.
 *
 * @return
 *     true if at least one READY priority exists.
 *
 * @return
 *     false if no READY task exists.
 */
static bool
nxt_scheduler_has_ready_tasks(void)
{
    return (g_scheduler.ready_bitmap != 0U);
}

/**
 * @brief Find the highest READY priority.
 *
 * Priorities are searched from highest to lowest.
 *
 * @return
 *     Highest READY priority.
 *
 * @retval -1
 *     No READY task exists.
 */
static int32_t
nxt_scheduler_highest_ready_priority(void)
{
    for (int32_t  p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
    {
        if (NXT_SCHEDULER_READY_CHECK(p))
            return p;
    }
    return -1;
}

/* ============================================================================
 * Task Selection
 * ========================================================================== */

/*
 * @brief Select the highest-priority READY task.
 *
 * The READY bitmap is used to locate the highest READY priority, after which
 * the head of that priority queue is returned.
 *
 * @return
 *     Pointer to the highest-priority READY task.
 *
 * @retval NULL
 *     No READY task exists.
 */
nxt_tcb_t *
nxt_scheduler_pick_highest_ready(void)
{
    nxt_priority_t p = nxt_scheduler_highest_ready_priority();

    if (p < 0)
        return NULL;

    nxt_list_t *list = &g_scheduler.ready_list[p];

    if (list->head == NULL)
        return NULL;

    return NXT_CONTAINER_OF(list->head, nxt_tcb_t, ready_node);

}


/* ============================================================================
 * READY Queue Management
 * ========================================================================== */

/**
 * @brief Insert a task into its READY queue.
 *
 * Tasks are appended to the tail of their priority queue. This preserves
 * Round-Robin ordering when a task becomes READY again.
 *
 * @param[in] tcb
 *     Task to insert.
 * @pre @p tcb is non-NULL, has a valid priority, and is not already linked.
 */
static void
nxt_scheduler_ready_insert(nxt_tcb_t *tcb)
{

    if (tcb == NULL)
        return;
    
    nxt_list_push_back(
        &g_scheduler.ready_list[tcb->priority],
        &tcb->ready_node);

    NXT_SCHEDULER_READY_SET(tcb->priority);

    tcb->state = NXT_TASK_READY;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_READY,
        &tcb->obj_header,
        tcb->priority,
        0
    );
}


/**
 * @brief Remove a task from its READY queue.
 *
 * The READY bitmap is cleared when the task's priority queue becomes empty.
 *
 * @param[in] tcb
 *     Task to remove.
 * @pre @p tcb is non-NULL, has a valid priority, and is linked in its READY
 * queue.
 */
static void
nxt_scheduler_ready_remove(nxt_tcb_t *tcb)
{
    if (tcb == NULL ||
        tcb->ready_node.owner != &g_scheduler.ready_list[tcb->priority])
        return;

    nxt_list_remove(
        &g_scheduler.ready_list[tcb->priority],
        &tcb->ready_node);

    if (g_scheduler.ready_list[tcb->priority].head == NULL) {
        NXT_SCHEDULER_READY_CLEAR(tcb->priority);
    }
}

/* ============================================================================
 * DELAY Queue Management
 * ========================================================================== */

/**
 * @brief Insert a task into the delayed list.
 *
 * @param[in] tcb
 *     Task to delay.
 */
static void
nxt_scheduler_delay_insert(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;

    nxt_list_push_back(
        &g_scheduler.delayed_list,
        &tcb->delay_node);

    tcb->state = NXT_TASK_DELAYED;
}

/**
 * @brief Remove a task from the delayed list.
 *
 * @param[in] tcb
 *     Task to remove.
 */
static void
nxt_scheduler_delay_remove(nxt_tcb_t *tcb)
{
    if (tcb == NULL || tcb->delay_node.owner != &g_scheduler.delayed_list)
        return;

    nxt_list_remove(
        &g_scheduler.delayed_list,
        &tcb->delay_node);
}


/* ============================================================================
 * SUSPENDED Queue Management
 * ========================================================================== */

/**
 * @brief Insert a task into the suspended list.
 *
 * @param[in] tcb
 *     Task to suspend.
 */
static void
nxt_scheduler_suspend_insert(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;

    nxt_list_push_back(
        &g_scheduler.suspended_list,
        &tcb->suspended_node);

    tcb->state = NXT_TASK_SUSPENDED;

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_SUSPEND,
        &tcb->obj_header,
        tcb->priority,
        0
    );
}


/**
 * @brief Remove a task from the suspended list.
 *
 * @param[in] tcb
 *     Task to resume.
 */
static void
nxt_scheduler_suspend_remove(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;
    
    nxt_list_remove(
        &g_scheduler.suspended_list,
        &tcb->suspended_node);
}

/* ============================================================================
 * Task Management
 * ========================================================================== */

/*
 * @brief Add a task to the scheduler.
 *
 * The task is inserted into its priority READY queue and its initial
 * Round-Robin time slice is configured.
 *
 * @param[in] tcb
 *     Task control block to add.
 *
 * @return
 *     NXT_KERNEL_OK on success.
 *
 * @return
 *     NXT_KERNEL_INVALID_PARAM if tcb is NULL.
 */
nxt_kernel_status_t
nxt_scheduler_add_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    /* Initialize the task's time slice before exposing it to the scheduler. */
    tcb->time_slice = tcb->time_quota;  

    nxt_scheduler_ready_insert(tcb);

    nxt_scheduler_policy_task_ready(tcb);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_CREATE,
        &tcb->obj_header,
        tcb->priority,
        tcb->state
    );

    return NXT_KERNEL_OK;
}

/*
 * @brief Remove a task from the scheduler.
 *
 * A running task is marked DELETED and the scheduler selects another task.
 *
 * @param[in] tcb
 *     Task to remove.
 *
 * @return
 *     NXT_KERNEL_OK on success.
 *
 * @return
 *     NXT_KERNEL_INVALID_PARAM if tcb is NULL.
 *
 * @warning BLOCKED tasks are removed via delay_node regardless of the
 * object-specific wait structure that caused the block. Removing the current
 * task clears g_scheduler.current_tcb before scheduling, which can publish a
 * NULL outgoing TCB to the architecture context-switch path.
 */
nxt_kernel_status_t
nxt_scheduler_remove_task(nxt_tcb_t *tcb)
{
    if (!tcb)
        return NXT_KERNEL_INVALID_PARAM;

    switch(tcb->state) {
        case NXT_TASK_READY:
        case NXT_TASK_RUNNING:
            nxt_scheduler_ready_remove(tcb);
            break;

        case NXT_TASK_BLOCKED:
        case NXT_TASK_DELAYED:
            nxt_scheduler_delay_remove(tcb);
            break;

        case NXT_TASK_SUSPENDED:
            nxt_scheduler_suspend_remove(tcb);
            break;

        default:
            break;
    }

    if (tcb->state == NXT_TASK_RUNNING){
        tcb->state = NXT_TASK_DELETED;

        NXTRACE_EVENT(
            NXT_TRACE_EVENT_TASK_DELETE,
            &tcb->obj_header,
            tcb->priority,
            0
        );

        nxt_scheduler_schedule();
    }

    tcb->state = NXT_TASK_DELETED;

    return NXT_KERNEL_OK;
}

/* ============================================================================
 * Blocking and Wakeup
 * ========================================================================== */

/*
 * @brief Delay the currently running task.
 *
 * The current task is removed from its READY queue and inserted into the
 * delayed list.
 *
 * @param[in] wake_ticks
 *     Absolute kernel tick at which the task should become READY.
 */
void
nxt_scheduler_delay_current_task(uint32_t wake_ticks)
{
    nxt_tcb_t *current =  g_scheduler.current_tcb;

    if (current == NULL) 
        return;

    if (current->state != NXT_TASK_RUNNING)
        return;

    nxt_scheduler_ready_remove(current);

    current->wake_tick = wake_ticks;           /* set wake time */

    nxt_scheduler_delay_insert(current);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_DELAY,
        &current->obj_header,
        wake_ticks,
        current->priority
    );

    /*  Request new task selection */
    nxt_scheduler_schedule();
}

/*
 * @brief Block the currently running task.
 *
 * Removes the current task from the READY queue and marks it BLOCKED.
 *
 * Object-specific synchronization primitives are responsible for placing
 * the task into their corresponding wait queue.
 */
void
nxt_scheduler_block_current(void)
{
    nxt_tcb_t *current;

    current = g_scheduler.current_tcb;
    if(current == NULL) {
        return;
    }

    if(current->state != NXT_TASK_RUNNING)  {
        return;
    }

    /* Remove from ready queue */
    nxt_scheduler_ready_remove(current);

    /* Mark blocked */
    current->state = NXT_TASK_BLOCKED;

    nxt_scheduler_policy_task_block(current);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_BLOCK,
        &current->obj_header,
        current->priority,
        0
    );

    /* Select next task */
    nxt_scheduler_schedule();
}

/*
 * @brief Make a task READY.
 *
 * @param[in] task
 *     Task to make READY.
 *
 * @note This helper neither removes a previous wait-list node nor calls the
 * policy task_ready callback. The caller owns both responsibilities.
 */
void
nxt_scheduler_ready_task(nxt_tcb_t *task)
{
    if (task == NULL) {
        return;
    }

    task->state = NXT_TASK_READY;

    nxt_scheduler_ready_insert(task);
}

/* ============================================================================
 * READY Queue Access
 * ========================================================================== */

/*
 * @brief Get the READY queue for a priority.
 *
 * @param[in] priority
 *     Priority whose READY queue is requested.
 *
 * @return
 *     Pointer to the READY queue.
 *
 * @retval NULL
 *     Priority is outside the configured range.
 */
nxt_list_t *
nxt_scheduler_get_ready_queue(uint32_t priority)
{
    if (priority >= NXT_MAX_PRIORITY)
        return NULL;

    return &g_scheduler.ready_list[priority];
}

/**
 * @brief Unblock a delayed task.
 *
 * The task is removed from the delayed list and appended to the tail of its
 * priority READY queue.
 *
 * @param[in] tcb
 *     Delayed task to unblock.
 */
void
nxt_scheduler_unblock_delay_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL) 
        return;

    if (tcb->state != NXT_TASK_DELAYED)
        return;
    
    nxt_scheduler_delay_remove(tcb);

    tcb->wake_tick = 0;

    nxt_scheduler_ready_insert(tcb);

    nxt_scheduler_policy_task_ready(tcb);

    /*
     * Preempt immediately if a higher priority task
     * has become ready.
     */
    if ((g_scheduler.current_tcb != NULL) &&
        (tcb->priority > g_scheduler.current_tcb->priority))
    {
        nxt_scheduler_schedule();
    }
}

/* ============================================================================
 * Delay Management
 * ========================================================================== */

/*
 * @brief Update delayed tasks.
 *
 * Checks all delayed tasks against the current kernel tick and moves expired
 * tasks to their READY queues.
 *
 * @param[in] cur_tick
 *     Current kernel tick.
 *
 * @details Expiry uses signed subtraction for uint32_t wrap handling. Each
 * expired task is passed to nxt_scheduler_unblock_delay_task(), which may
 * schedule immediately if that task outranks the current task.
 */
void
nxt_scheduler_update_delays(uint32_t cur_tick)
{
    nxt_list_node_t *node = g_scheduler.delayed_list.head;

    while (node != NULL)
    {
        nxt_list_node_t *next = node->next;

        nxt_tcb_t *tcb = NXT_CONTAINER_OF(node, nxt_tcb_t, delay_node);

        if ((int32_t)(cur_tick - tcb->wake_tick) >= 0)
        {
            nxt_scheduler_unblock_delay_task(tcb);
        }

        node = next;
    }
}

/* ============================================================================
 * Suspension Management
 * ========================================================================== */

/*
 * @brief Suspend a task.
 *
 * READY and RUNNING tasks are removed from the READY queue and placed in the
 * suspended list.
 *
 * BLOCKED tasks are removed through their delay_node before suspension.
 *
 * @param[in] tcb
 *     Task to suspend.
 *
 * @warning A BLOCKED task must actually be linked through delay_node; otherwise
 * the unconditional list removal can corrupt the delayed list.
 */
nxt_kernel_status_t
nxt_scheduler_suspend_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (tcb->state == NXT_TASK_BLOCKED ||
        tcb->state == NXT_TASK_SUSPENDED ||
        tcb->state == NXT_TASK_DELETED)
        return NXT_KERNEL_TASK_INVALID_STATE;

    switch (tcb->state)
    {
        case NXT_TASK_READY:
        case NXT_TASK_RUNNING:

            nxt_scheduler_ready_remove(tcb);
            break;
        case NXT_TASK_BLOCKED:

            nxt_scheduler_delay_remove(tcb);
            break;
        default:
            break;
    }

    nxt_scheduler_suspend_insert(tcb);

    if (tcb == g_scheduler.current_tcb)
        nxt_scheduler_schedule();

    return NXT_KERNEL_OK;
}

/*
 * @brief Resume a suspended task.
 *
 * The task is appended to the tail of its priority READY queue.
 *
 * @param[in] tcb
 *     Task to resume.
 */
nxt_kernel_status_t
nxt_scheduler_resume_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (tcb->state != NXT_TASK_SUSPENDED)
        return NXT_KERNEL_TASK_INVALID_STATE;

    nxt_scheduler_suspend_remove(tcb);

    nxt_scheduler_ready_insert(tcb);

    nxt_scheduler_policy_task_ready(tcb);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_RESUME,
        &tcb->obj_header,
        tcb->priority,
        0
    );

    /*
     * Immediately preempt lower priority tasks.
     */
    if ((g_scheduler.current_tcb != NULL) &&
        (tcb->priority > g_scheduler.current_tcb->priority)){
        nxt_scheduler_schedule();
    }

    return NXT_KERNEL_OK;

}

/**
 * @brief Delete a task.
 *
 * Notifies the scheduling policy and removes the task from scheduler-owned
 * queues.
 *
 * @param[in] tcb
 *     Task to delete.
 *
 * @note Running-task deletion can emit TASK_DELETE once in
 * nxt_scheduler_remove_task() and again in this wrapper.
 */
void
nxt_scheduler_delete_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;

    nxt_scheduler_policy_task_remove(tcb);

    (void)nxt_scheduler_remove_task(tcb);

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_DELETE,
        &tcb->obj_header,
        tcb->priority,
        0
    );

    /*
     * Memory cleanup will be implemented when
     * dynamic allocation is added.
     */
}

/*
 * @brief Select a task using pure Round-Robin ordering.
 *
 * The scheduler operates on the READY queue of the current task when possible;
 * it does not rotate globally across tasks at other priorities.
 *
 * @note This function does not modify queue ordering. It selects the current
 * node's successor and wraps to the list head.
 *
 * @return
 *     Selected READY task.
 *
 * @retval NULL
 *     No READY task exists.
 */
nxt_tcb_t *
nxt_scheduler_pick_round_robin(void)
{
    if (g_scheduler.current_tcb == NULL)
        return nxt_scheduler_pick_highest_ready();

    nxt_list_t *queue = &g_scheduler.ready_list[g_scheduler.current_tcb->priority];

    if (queue->head == NULL)
        return nxt_scheduler_pick_highest_ready();

    nxt_list_node_t *node = g_scheduler.current_tcb->ready_node.next;

    if (node == NULL)
        node = queue->head;

    return NXT_CONTAINER_OF(node, nxt_tcb_t, ready_node);
}

/*
 * @brief Select a task using Priority Round-Robin scheduling.
 *
 * Scheduling behavior:
 *
 *   1. Select the highest-priority READY queue.
 *   2. Select the task at the head of that queue.
 *   3. At the current priority, select the node after the current task and wrap.
 *
 * This function performs selection only and does not mutate queue ordering.
 * Consequently, any scheduling call can choose an equal-priority successor,
 * even when a time slice did not expire.
 *
 * @return
 *     Selected READY task.
 *
 * @retval NULL
 *     No READY task exists.
 */
nxt_tcb_t *
nxt_scheduler_pick_priority_rr(void)
{
    nxt_tcb_t  *task;

    for (int32_t p = (int32_t)(NXT_MAX_PRIORITY - 1); p >= 0; p--)
    {
        nxt_list_t *queue = &g_scheduler.ready_list[p];
        nxt_list_node_t *head = queue->head;

        if (head == NULL)
            continue;

        nxt_tcb_t *task =
            NXT_CONTAINER_OF(
                head,
                nxt_tcb_t,
                ready_node);
        
        /*
         * The highest-priority queue has one task.
         * Keep running it if it is already current.
         */
        if (head->next == NULL || head->next == head) {
            return task;
        }

        /*
         * If the current task is at the head, select its successor.
         * Otherwise, select the queue head.
         */
        if (task == g_scheduler.current_tcb) {
            nxt_list_node_t *node = head->next;

            if (node == head)
                return task;

            return NXT_CONTAINER_OF(
                node, nxt_tcb_t, ready_node);
        }

        return task;
    }

    return NULL;
}

/*
 * @brief Rotate the current task to the tail of its priority queue.
 *
 * This is the only scheduler-core operation that changes Round-Robin
 * ordering.
 *
 * @note
 *     The current task remains READY-list resident while RUNNING.
 */
void
nxt_scheduler_rotate_current_priority(void)
{
    if (g_scheduler.current_tcb == NULL)
        return;

    nxt_list_t *queue = &g_scheduler.ready_list[g_scheduler.current_tcb->priority];

    NXTRACE_EVENT(
        NXT_TRACE_EVENT_TASK_ROTATE,
        &g_scheduler.current_tcb->obj_header,
        g_scheduler.current_tcb->priority,
        queue->size
    );

    if (queue->size <= 1)
        return;
        
    nxt_list_remove(queue, &g_scheduler.current_tcb->ready_node);

    nxt_list_push_back(queue, &g_scheduler.current_tcb->ready_node);

}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
