/**
 * ============================================================================
 * @file    nxt_scheduler.c
 * @brief   NxtCore-SRT Scheduler Implementation
 * ============================================================================
 *
 * This file implements the core scheduler functionality.
 *
 * Scheduler responsibilities:
 *
 *  - Maintain scheduler state
 *  - Manage ready queues
 *  - Select next runnable task
 *  - Handle task state transitions
 *  - Manage delayed and suspended tasks
 *  - Trigger context switching
 *
 * The scheduler does not:
 *
 *  - Save CPU registers
 *  - Restore CPU registers
 *  - Handle architecture specific context switching
 *
 * Context switching is implemented in:
 *
 *      nxt_port.c
 *
 * ============================================================================
 */
#include "nxt_scheduler.h"

#include "nxt_priority.h"
#include "nxt_scheduler_policy.h"
#include "nxt_list.h"
#include "nxt_port.h"
#include "nxt_tcb.h"
#include "nxt_config.h"
#include "nxt_debug.h"
#include "nxt_stack.h"
#include "nxt_panic.h"
#include "nxt_mutex.h"

#include <stddef.h>
#include <string.h>

/* ============================================================================
 * Scheduler Global Object
 * ============================================================================ */
static nxt_scheduler_control_t g_scheduler;

/* These pointers are accessed by architecture specific
 * context switch code. 
 */
nxt_tcb_t volatile *nxt_current_tcb = NULL;
nxt_tcb_t volatile *nxt_next_tcb    = NULL;


/* ============================================================================
 * Internal Macros
 * ============================================================================
 */

/* Ready bitmap operations */
#define READY_SET(p)      (g_scheduler.ready_bitmap |=  (1U << (p)))
#define READY_CLR(p)      (g_scheduler.ready_bitmap &= ~(1U << (p)))
#define READY_CHECK(p)    (g_scheduler.ready_bitmap &   (1U << (p)))


/* ============================================================================
 * Internal Function Prototypes
 * ============================================================================
 */
static bool nxt_scheduler_has_ready_tasks(void);

/* ============================================================================
 * Scheduler Initialization
 * ============================================================================ */
/**
 * @brief Initialize scheduler.
 *
 * Initializes:
 *
 *  • Scheduler control block
 *  • Ready queues
 *  • Delayed list
 *  • Suspended list
 *  • Scheduler state
 */
void nxt_scheduler_init(void)
{
    memset(&g_scheduler,0,sizeof(g_scheduler));

    for (int i = 0; i < NXT_MAX_PRIORITY; i++) {
        nxt_list_init(&g_scheduler.ready_list[i]);
    }

    nxt_list_init(&g_scheduler.delayed_list);
    nxt_list_init(&g_scheduler.suspended_list);

    g_scheduler.state = NXT_SCHEDULER_INITIALIZED;

    g_scheduler.ready_bitmap = 0u;
    g_scheduler.next_tcb    = NULL;
    g_scheduler.current_tcb = NULL;
    g_scheduler.idle_tcb    = NULL;

    nxt_current_tcb = NULL;
    nxt_next_tcb    = NULL;
}

/* ============================================================================
 * Scheduler Start
 * ============================================================================ */
/**
 * @brief Start scheduler.
 *
 * Starts the scheduler
 */
void nxt_scheduler_start(void)
{
    nxt_tcb_t *selected = NULL;

    if (!nxt_scheduler_has_ready_tasks())
        return;

    for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--) {
        if (g_scheduler.ready_list[p].head != NULL) {
            selected =
                NXT_CONTAINER_OF(g_scheduler.ready_list[p].head, nxt_tcb_t, ready_node);
            break;
        }
    }

    if (selected == NULL)
        return;

    selected->state         = NXT_TASK_RUNNING;
    g_scheduler.current_tcb = selected;
    g_scheduler.state       = NXT_SCHEDULER_RUNNING;

    nxt_current_tcb = selected;
    nxt_next_tcb    = selected;

    nxt_cpu_stats_task_switch_in(selected);
    
    nxt_debug_event(
        NXT_EVT_SCHEDULER_START,
        (uint32_t)selected,
        0
    );
}

/* =========================================================
 * GET CURRENT TASK
 * ========================================================= */
nxt_tcb_t* nxt_scheduler_get_current(void)
{
    return g_scheduler.current_tcb;
}


/* ============================================================================
 * Scheduler State
 * ============================================================================
 */
bool nxt_scheduler_is_running(void){
    if (g_scheduler.state == NXT_SCHEDULER_RUNNING)
        return true;
    return false;
}

void nxt_scheduler_update_time_slice(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    if (current == NULL)
        return;

    /* Only rotate when there is another task
       at the same priority. */
    if (g_scheduler.ready_list[current->priority].size <= 1)
        return;

    if (--current->time_slice == 0)
    {
        current->state = NXT_TASK_READY; 
        current->time_slice = current->time_quota;

        /* Move current task to end of ready queue */
        nxt_list_remove(&g_scheduler.ready_list[current->priority],
                        &current->ready_node);

        nxt_list_push_back(&g_scheduler.ready_list[current->priority],
                           &current->ready_node);

        nxt_scheduler_schedule();
    }
}


/* =========================================================
 * SCHEDULER CORE
 * ========================================================= */

void nxt_scheduler_schedule(void)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    nxt_tcb_t *prev = g_scheduler.current_tcb;
    nxt_tcb_t *next = nxt_scheduler_policy_select_next();

    if (!next || next == prev){
        nxt_kernel_exit_critical(irq_state);
        return;
    }

    if (prev != NULL){
        /* Update stack usage statistics */
        nxt_stack_update_usage(prev);
        uint32_t used;
        used = nxt_stack_get_usage(prev); // testing

        /* Check stack corruption */
        if (nxt_stack_check_overflow(prev) != NXT_KERNEL_OK)
            NXT_KERNEL_PANIC(NXT_PANIC_STACK_OVERFLOW, "Stack Overflow");

        /* CPU statistics */
        nxt_cpu_stats_task_switch_out(prev);

        if (prev->state == NXT_TASK_RUNNING)
            prev->state = NXT_TASK_READY;
    }
    
    next->state = NXT_TASK_RUNNING;
    nxt_cpu_stats_task_switch_in(next);

    nxt_debug_event(NXT_EVT_TASK_SWITCH,
                (uint32_t)prev,
                (uint32_t)next);

    

    nxt_current_tcb = prev;
    nxt_next_tcb    = next;

    g_scheduler.current_tcb = next;
    g_scheduler.next_tcb = NULL;


    nxt_kernel_exit_critical(irq_state);

    nxt_trigger_context_switch();
}

/* =========================================================
 * Internal Helper Functions
 * ========================================================= */
/**
 * @brief Determine whether any READY task exists.
 *
 * @retval true
 *     At least one ready queue contains a task.
 *
 * @retval false
 *     No runnable task exists.
 */
static bool nxt_scheduler_has_ready_tasks(void)
{
    for (int p = 0; p < NXT_MAX_PRIORITY; p++)
    {
        if (g_scheduler.ready_list[p].head != NULL)
            return true;
    }
    return false;
}

/**
 * @brief Return the highest READY priority.
 *
 * Uses the scheduler ready bitmap.
 *
 * @return Priority number.
 *
 * @retval -1
 *     No READY task.
 */
static int32_t  nxt_scheduler_highest_ready_priority(void)
{
    for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
    {
        if (READY_CHECK(p))
            return p;
    }
    return -1;
}

/**
 * @brief Return the highest hightest ready task
 *
 * Uses the scheduler ready list.
 *
 * @return highest ready task.
 *
 * @retval NULL
 *     No READY task.
 */
nxt_tcb_t* nxt_scheduler_pick_highest_ready(void){
    nxt_priority_t p = nxt_scheduler_highest_ready_priority();

    if (p < 0)
        return NULL;

    nxt_list_t *list = &g_scheduler.ready_list[p];

    if (list->head == NULL)
        return NULL;

    return NXT_CONTAINER_OF(list->head, nxt_tcb_t, ready_node);

}


/* ============================================================================
 * Ready Queue Helpers
 * ============================================================================ */
/**
 * @brief Insert a task into its READY queue.
 *
 * The task is appended to the end of the priority queue
 * to preserve Round Robin ordering.
 */
static inline void nxt_scheduler_ready_insert(nxt_tcb_t *tcb)
{
    
    nxt_list_push_back(
        &g_scheduler.ready_list[tcb->priority],
        &tcb->ready_node);

    READY_SET(tcb->priority);

    tcb->state = NXT_TASK_READY;
}


/**
 * @brief Remove a task from its READY queue.
 *
 * If the queue becomes empty, the corresponding bitmap
 * bit is cleared.
 */
static inline void nxt_scheduler_ready_remove(nxt_tcb_t *tcb)
{
    nxt_list_remove(
        &g_scheduler.ready_list[tcb->priority],
        &tcb->ready_node);

    if (g_scheduler.ready_list[tcb->priority].head == NULL)
    {
        READY_CLR(tcb->priority);
    }
}

/**
 * @brief Insert task into delayed list.
 */
static inline void nxt_scheduler_delay_insert(nxt_tcb_t *tcb)
{
    nxt_list_push_back(
        &g_scheduler.delayed_list,
        &tcb->delay_node);

    tcb->state = NXT_TASK_DELAYED;
}

/**
 * @brief Remove task from delayed list.
 */
static inline void nxt_scheduler_delay_remove(nxt_tcb_t *tcb)
{
    nxt_list_remove(
        &g_scheduler.delayed_list,
        &tcb->delay_node);
}


/**
 * @brief Insert task into suspended list.
 */
static inline void nxt_scheduler_suspend_insert(nxt_tcb_t *tcb)
{
    nxt_list_push_back(
        &g_scheduler.suspended_list,
        &tcb->suspended_node);

    tcb->state = NXT_TASK_SUSPENDED;
}


/**
 * @brief Remove task from suspended list.
 */
static inline void nxt_scheduler_suspend_remove(nxt_tcb_t *tcb)
{
    nxt_list_remove(
        &g_scheduler.suspended_list,
        &tcb->suspended_node);
}

/* ============================================================================
 * Task Management
 * ============================================================================ */
/* =========================================================
 * ADD TASK
 * ========================================================= */
nxt_kernel_status_t nxt_scheduler_add_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_scheduler_ready_insert(tcb);

    /* Initialize Round Robin time slice. */
    tcb->time_slice = tcb->time_quota;  

    return NXT_KERNEL_OK;
}

/* =========================================================
 * REMOVE TASK
 * ========================================================= */
nxt_kernel_status_t nxt_scheduler_remove_task(nxt_tcb_t *tcb)
{
    if (!tcb)
        return NXT_KERNEL_INVALID_PARAM;

    switch(tcb->state) {
        case NXT_TASK_READY:
        case NXT_TASK_RUNNING:

            nxt_scheduler_ready_remove(tcb);
            break;
        case NXT_TASK_BLOCKED:

            nxt_scheduler_delay_remove(tcb);
            break;

        case NXT_TASK_SUSPENDED:

            nxt_scheduler_suspend_remove(tcb);
            break;

        default:
            break;
    }

    if (g_scheduler.current_tcb == tcb)
        g_scheduler.current_tcb = NULL;

    if (tcb->state == NXT_TASK_RUNNING){
        tcb->state = NXT_TASK_DELETED;
        nxt_scheduler_schedule();
    }

    tcb->state = NXT_TASK_DELETED;

    return NXT_KERNEL_OK;
}

/* =========================================================
 * DELAY CURRENT TASK
 * ========================================================= */
void nxt_scheduler_delay_current_task(uint32_t wake_ticks)
{
    nxt_tcb_t *current =  g_scheduler.current_tcb;

    if (current == NULL) 
        return;

    if (current->state != NXT_TASK_RUNNING)
        return;

    current->wake_tick = wake_ticks;           /* set wake time */
    current->state     = NXT_TASK_DELAYED;     /* set task state */

    nxt_scheduler_ready_remove(current);

    nxt_scheduler_delay_insert(current);

    /*  Request new task selection */
    nxt_scheduler_schedule();

}

/* Block waiting for object */
void nxt_scheduler_block_current(void)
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

    /* Select next task */
    nxt_scheduler_schedule();
}

/* Move READY */
void nxt_scheduler_ready_task( nxt_tcb_t *task)
{
    if (task == NULL) {
        return;
    }

    task->state = NXT_TASK_READY;

    nxt_scheduler_ready_insert(task);
}

/* =========================================================
 * Delay timeout expiry
 * ========================================================= */
void nxt_scheduler_unblock_delay_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL) 
        return;

    if (tcb->state != NXT_TASK_DELAYED)
        return;
    
    nxt_scheduler_delay_remove(tcb);

    tcb->wake_tick = 0;

    nxt_scheduler_ready_insert(tcb);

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

void nxt_scheduler_unblock_wait_task( nxt_tcb_t *task) {

    if(task == NULL){
        return;
    }

    if(task->state != NXT_TASK_BLOCKED || task->wait_timeout_tick != 0) {
        return;
    }

    /* Remove timeout tracking */
    nxt_list_remove(
        &g_scheduler.timeout_list,
        &task->timeout_node);

    task->wait_timeout_tick = 0;

    nxt_scheduler_ready_task(task);

    /* Priority preemption */
    if((g_scheduler.current_tcb != NULL) &&
       (task->priority >
        g_scheduler.current_tcb->priority))
    {
        nxt_scheduler_schedule();
    }
}

/* =========================================================
 * UPDATE DELAYS
 * ========================================================= */
void nxt_scheduler_update_delays(uint32_t cur_tick)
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

/* =========================================================
 * INSERT TASK INTO TIMEOUT LIST
 * ========================================================= */
void nxt_scheduler_timeout_insert(nxt_tcb_t *task)
{
    nxt_list_node_t *node;

    if(task == NULL) {
        return;
    }

    /* Invalid timeout */
    if(task->wait_timeout_tick == 0) {
        return;
    }

    /* Empty list */
    if(nxt_list_is_empty( &g_scheduler.timeout_list)) {
        nxt_list_push_back(
            &g_scheduler.timeout_list,
            &task->timeout_node);

        return;
    }

    /* Insert sorted by timeout tick */
    node = g_scheduler.timeout_list.head;

    while(node != NULL)
    {
        nxt_tcb_t *current =
            NXT_CONTAINER_OF( node, nxt_tcb_t, timeout_node);

        /* Insert before current node */
        if((int32_t)
          (task->wait_timeout_tick -
           current->wait_timeout_tick) < 0) {

            nxt_list_insert_before(
                &g_scheduler.timeout_list,
                node,
                &task->timeout_node);

            return;
        }


        node = node->next;
    }

    /* Insert at end */
    nxt_list_push_back(
        &g_scheduler.timeout_list,
        &task->timeout_node);
}

/* =========================================================
 * REMOVE TASK FROM TIMEOUT LIST
 * ========================================================= */

void nxt_scheduler_timeout_remove(nxt_tcb_t *task) {
    
    if(task == NULL) {
        return;
    }

    /* Task is not waiting for timeout */
    if(task->wait_timeout_tick == 0) {
        return;
    }

    nxt_list_remove(
        &g_scheduler.timeout_list,
        &task->timeout_node);

    task->wait_timeout_tick = 0;
}

/* =========================================================
 * UPDATE TIMEOUTS
 * ========================================================= */
void nxt_scheduler_update_timeout(uint32_t cur_tick)
{
    nxt_list_node_t *node = g_scheduler.timeout_list.head;

    while (node != NULL)
    {
        nxt_list_node_t *next = node->next;

        nxt_tcb_t *tcb = NXT_CONTAINER_OF(node, nxt_tcb_t, timeout_node);

        /* Check timeout expiry */
        if ((int32_t)(cur_tick - tcb->wait_timeout_tick) >= 0)
        {
            /* Remove from timeout list */
            nxt_list_remove(
                &g_scheduler.timeout_list,
                &tcb->timeout_node);

            /*
             * Allow waiting object
             * to remove this task
             *
             * mutex/semaphore/queue
             */
            if(tcb->timeout_cb != NULL)
            {
                tcb->timeout_cb(tcb);
            }

            /* Set timeout result */
            tcb->wait_result       = NXT_KERNEL_TIMEOUT;
            tcb->wait_object       = NULL;
            tcb->wait_timeout_tick = 0;
            tcb->timeout_cb        = NULL;

            /* Updating syscall return value */
            if (tcb->pending_syscall != NULL) {
                tcb->pending_syscall->ret = NXT_KERNEL_TIMEOUT;
                tcb->pending_syscall = NULL;
            }

            /* Wake task */
            nxt_scheduler_unblock_wait_task(tcb);
        }

        node = next;
    }
}

/* =========================================================
 * SUSPEND TASK
 * ========================================================= */
void nxt_scheduler_suspend_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;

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
}

/* =========================================================
 * RESUME TASK
 * ========================================================= */
void nxt_scheduler_resume_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
        return;

    if (tcb->state != NXT_TASK_SUSPENDED)
        return;

    nxt_scheduler_suspend_remove(tcb);

    nxt_scheduler_ready_insert(tcb);

    /*
     * Immediately preempt lower priority tasks.
     */
    if ((g_scheduler.current_tcb != NULL) &&
        (tcb->priority > g_scheduler.current_tcb->priority)){
        nxt_scheduler_schedule();
    }

}

/* =========================================================
 * DELETE TASK
 * ========================================================= */
void nxt_scheduler_delete_task(nxt_tcb_t *tcb)
{
    if (tcb == NULL)
    {
        return;
    }

    (void)nxt_scheduler_remove_task(tcb);

    /*
     * Memory cleanup will be implemented when
     * dynamic allocation is added.
     */
}

/* =========================================================
 * PICK ROUND ROBIN TASK
 * =========================================================
 *
 * Returns the next task using pure Round Robin.
 *
 * All priorities are ignored.
 *
 * Scheduling policy:
 *     Round Robin
 *
 * Time Complexity:
 *     O(1)
 * ========================================================= */
nxt_tcb_t *nxt_scheduler_pick_round_robin(void)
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

/* =========================================================
 * PICK PRIORITY ROUND ROBIN TASK
 * =========================================================
 *
 * Scheduling policy:
 *
 * 1. Select highest priority READY queue.
 * 2. Execute tasks of that priority using Round Robin.
 * 3. Lower priorities execute only when no higher priority
 *    task is READY.
 *
 * Time Complexity:
 *     O(N priorities)
 * ========================================================= */
nxt_tcb_t *nxt_scheduler_pick_priority_rr(void)
{
    for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
    {
        nxt_list_t *queue = &g_scheduler.ready_list[p];

        if (queue->head == NULL)
            continue;

        /* Different priority */
        if ((g_scheduler.current_tcb == NULL) ||
            (g_scheduler.current_tcb->priority != p))
        {
            return NXT_CONTAINER_OF(
                queue->head,
                nxt_tcb_t,
                ready_node);
        }

        /* Same priority */
        nxt_list_node_t *node = g_scheduler.current_tcb->ready_node.next;

        if (node == NULL)
            node = queue->head;

        return NXT_CONTAINER_OF(
            node,
            nxt_tcb_t,
            ready_node);
    }

    return NULL;
}

/* =========================================================
 * ROTATE CURRENT PRIORITY QUEUE
 * =========================================================
 *
 * Moves the currently running task to the end of its ready
 * queue.
 *
 * Used when:
 *   - Time slice expires
 *   - Task explicitly yields
 *
 * Only affects tasks within the same priority level.
 *
 * Time Complexity:
 *     O(1)
 * ========================================================= */
void nxt_scheduler_rotate_current_priority(void)
{
    if (g_scheduler.current_tcb == NULL)
        return;

    nxt_list_t *queue = &g_scheduler.ready_list[g_scheduler.current_tcb->priority];

    if (queue->size <= 1)
        return;

    nxt_list_remove(queue, &g_scheduler.current_tcb->ready_node);

    nxt_list_push_back(queue, &g_scheduler.current_tcb->ready_node);
}
