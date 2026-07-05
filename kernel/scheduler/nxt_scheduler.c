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
#include <stddef.h>

/* =========================================================
 * GLOBAL STATE
 * ========================================================= */
#define NXT_MAX_PRIORITY NXT_CONFIG_MAX_PRIORITY

static uint32_t ready_bitmap;

static nxt_list_t ready_list[NXT_MAX_PRIORITY];
static nxt_list_t delay_list;
static nxt_list_t suspended_list;

static nxt_tcb_t *current_tcb = NULL;
static nxt_tcb_t *next_tcb    = NULL;

static bool g_nxt_scheduler_running = false;

/* exposed for PendSV */
nxt_tcb_t *nxt_current_tcb = NULL;
nxt_tcb_t *nxt_next_tcb    = NULL;


/* =========================================================
 * MACRO
 * ========================================================= */

#define NXT_CONTAINER_OF(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

#define READY_SET(p)      (ready_bitmap |=  (1U << (p)))
#define READY_CLR(p)      (ready_bitmap &= ~(1U << (p)))
#define READY_CHECK(p)    (ready_bitmap &   (1U << (p)))
/* =========================================================
 * INIT
 * ========================================================= */

void nxt_scheduler_init(void)
{
    for (int i = 0; i < NXT_MAX_PRIORITY; i++)
        nxt_list_init(&ready_list[i]);

    nxt_list_init(&delay_list);
    nxt_list_init(&suspended_list);

    current_tcb = NULL;
    next_tcb    = NULL;
}

void nxt_scheduler_update_time_slice(void)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();

    if (current == NULL)
        return;

    /* Only rotate when there is another task
       at the same priority. */
    if (ready_list[current->priority].size <= 1)
        return;

    if (--current->time_slice == 0)
    {
        current->state = NXT_TASK_READY; 
        current->time_slice = current->time_quota;

        /* Move current task to end of ready queue */
        nxt_list_remove(&ready_list[current->priority],
                        &current->ready_node);

        nxt_list_push_back(&ready_list[current->priority],
                           &current->ready_node);

        nxt_scheduler_schedule();
    }
}

/* =========================================================
 * ADD TASK
 * ========================================================= */

nxt_kernel_status_t nxt_scheduler_add_task(nxt_tcb_t *tcb)
{
    if (!tcb)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_list_push_back(&ready_list[tcb->priority], &tcb->ready_node);

    READY_SET(tcb->priority);

    tcb->time_slice = tcb->time_quota;   // init RR

    /* first task becomes current candidate */
    if (current_tcb == NULL)
        current_tcb = tcb;

    return NXT_KERNEL_OK;
}

/* =========================================================
 * PICK NEXT TASK (ROUND ROBIN)
 * ========================================================= */

// static nxt_tcb_t* pick_next_rr(void)
// {
//     if (ready_list.head == NULL)
//         return current_tcb;

//     nxt_list_node_t *node;

//     if (current_tcb == NULL) {
//         node  = ready_list.head;
//     }
//     else {
//         node = current_tcb->ready_node.next;
//     }

//     if (node == NULL)
//         node = ready_list.head;

//     return NXT_CONTAINER_OF(node, nxt_tcb_t, ready_node);;
// }

/* =========================================================
 * PICK NEXT TASK 
 * ========================================================= */
// static nxt_tcb_t* pick_next_task(void)
// {
//     /* highest priority first */
//     for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
//     {
//         if (ready_list[p].head != NULL)
//         {
//             nxt_list_node_t *node;

//             if (current_tcb && current_tcb->priority == p)
//             {
//                 node = current_tcb->ready_node.next;

//                 if (node == NULL)
//                     node = ready_list[p].head;
//             }
//             else
//             {
//                 node = ready_list[p].head;
//             }

//             return NXT_CONTAINER_OF(node, nxt_tcb_t, ready_node);
//         }
//     }

//     return current_tcb;
// }

/* =========================================================
 * SCHEDULER CORE
 * ========================================================= */

void nxt_scheduler_schedule(void)
{
    uint32_t irq_state = nxt_kernel_enter_critical();

    nxt_tcb_t *prev = current_tcb;
    nxt_tcb_t *next = nxt_scheduler_policy_select_next();

    if (!next || next == prev){
        nxt_kernel_exit_critical(irq_state);
        return;
    }

    if (prev){
        nxt_stack_update_usage(prev);
        uint32_t used;
        used = nxt_stack_get_usage(prev); // testing

        if (nxt_stack_check_overflow(prev) != NXT_KERNEL_OK)
            NXT_KERNEL_PANIC(NXT_PANIC_STACK_OVERFLOW, "Stack Overflow");

        nxt_cpu_stats_task_switch_out(prev);

        prev->state = NXT_TASK_READY;
    }
    
    next->state = NXT_TASK_RUNNING;
    nxt_cpu_stats_task_switch_in(next);

    nxt_debug_event(NXT_EVT_TASK_SWITCH,
                (uint32_t)current_tcb,
                (uint32_t)next);

    nxt_next_tcb    = next;
    nxt_current_tcb = current_tcb;
    current_tcb     = next;

    nxt_kernel_exit_critical(irq_state);

    nxt_trigger_context_switch();
}


/* =========================================================
 * UPDATE DELAYED
 * ========================================================= */
// void nxt_scheduler_update_delays(void)
// {
//     nxt_list_node_t *node = delay_list.head;

//     while (node)
//     {
//         nxt_tcb_t *tcb = NXT_CONTAINER_OF(node, nxt_tcb_t, delay_node);
//         node = node->next;

//         if ((int32_t)(nxt_tick - tcb->wake_tick) >= 0)
//         {
//             nxt_list_remove(&delay_list, &tcb->delay_node);
//             tcb->state = TASK_STATE_READY;
//             nxt_list_insert_back(&ready_list, &tcb->ready_node);
//         }
//     }
// }

/* =========================================================
 * START FIRST TASK
 * ========================================================= */

 static bool has_ready_tasks(void)
{
    for (int p = 0; p < NXT_MAX_PRIORITY; p++)
    {
        if (ready_list[p].head != NULL)
            return true;
    }
    return false;
}

static inline int highest_priority_ready(void)
{
    for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
    {
        if (READY_CHECK(p))
            return p;
    }
    return -1;
}

nxt_tcb_t* nxt_scheduler_pick_highest_ready(void){
    nxt_priority_t p = highest_priority_ready();

    if (p < 0)
        return NULL;

    nxt_list_t *list = &ready_list[p];

    if (list->head == NULL)
        return NULL;

    return NXT_CONTAINER_OF(list->head, nxt_tcb_t, ready_node);

}

void nxt_scheduler_start(void)
{
    nxt_tcb_t *selected = NULL;

    if (!has_ready_tasks())
        return;

    for (int p = NXT_MAX_PRIORITY - 1; p >= 0; p--)
    {
        if (ready_list[p].head != NULL)
        {
            selected =
                NXT_CONTAINER_OF(ready_list[p].head, nxt_tcb_t, ready_node);

            break;
        }
    }

    if (selected == NULL)
        return;

    selected->state    = NXT_TASK_RUNNING;
    current_tcb        = selected;
    nxt_current_tcb    = selected;
    nxt_next_tcb       = selected;

    nxt_cpu_stats_task_switch_in(selected);
    g_nxt_scheduler_running = true;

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
    return current_tcb;
}

/* =========================================================
 * REMOVE TASK
 * ========================================================= */

bool nxt_scheduler_remove_task(nxt_tcb_t *tcb)
{
    if (!tcb)
        return false;

    nxt_list_remove(&ready_list[tcb->priority], &tcb->ready_node);


    if(ready_list[tcb->priority].head == NULL)
        READY_CLR(tcb->priority);

    if (current_tcb == tcb)
        current_tcb = NULL;

    return true;
}

/* =========================================================
 * BLOCK CURRENT TASK
 * ========================================================= */

void nxt_scheduler_block_current_task(uint32_t wake_ticks)
{
    nxt_tcb_t *t = current_tcb;

    if (t == NULL) 
        return;

    if (t->state != NXT_TASK_RUNNING && t->state != NXT_TASK_READY)
        return;

    t->wake_tick = wake_ticks;       /* set wake time */
    t->state = NXT_TASK_BLOCKED;     /* set task state */

    nxt_list_remove(&ready_list[t->priority], &t->ready_node);
    READY_CLR(t->priority);    /* remove from ready list */
    nxt_list_push_back(&delay_list, &t->delay_node); /* add to delay list */


    nxt_scheduler_schedule();

}

/* =========================================================
 * UNBLOCK CURRENT TASK
 * ========================================================= */

void nxt_scheduler_unblock_current_task(nxt_tcb_t *tcb)
{
    
    
    nxt_list_remove(&delay_list, &tcb->delay_node);

    tcb->state     = NXT_TASK_READY;
    tcb->wake_tick = 0;

    nxt_list_push_back(&ready_list[tcb->priority], &tcb->ready_node);
    
    READY_SET(tcb->priority);
}

/* =========================================================
 * UPDATE DELAYS
 * ========================================================= */

void nxt_scheduler_update_delays(uint32_t cur_tick)
{
    nxt_list_node_t *node = delay_list.head;

    while (node != NULL)
    {
        nxt_list_node_t *next = node->next;

        nxt_tcb_t *tcb = NXT_CONTAINER_OF(node, nxt_tcb_t, delay_node);

        if ((int32_t)(cur_tick - tcb->wake_tick) >= 0)
        {
            nxt_scheduler_unblock_current_task(tcb);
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

            nxt_list_remove(&ready_list[tcb->priority], &tcb->ready_node);
            break;

        case NXT_TASK_BLOCKED:

            nxt_list_remove(&delay_list, &tcb->delay_node);
            break;

        default:
            break;
    }

    tcb->state = NXT_TASK_SUSPENDED;

    nxt_list_push_back(&suspended_list, &tcb->suspended_node);

    if (tcb == current_tcb)
    {
        READY_SET(tcb->priority);

        nxt_scheduler_schedule();
    }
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

    nxt_list_remove(&suspended_list, &tcb->suspended_node);

    tcb->state = NXT_TASK_READY;

    nxt_list_push_back(&ready_list[tcb->priority], &tcb->ready_node);

    nxt_scheduler_schedule();
}

void nxt_scheduler_delete_task(nxt_tcb_t *tcb)
{

}

bool nxt_scheduler_is_runing(void){
    return g_nxt_scheduler_running;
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
    if (current_tcb == NULL)
        return nxt_scheduler_pick_highest_ready();

    nxt_list_t *queue = &ready_list[current_tcb->priority];

    if (queue->head == NULL)
        return nxt_scheduler_pick_highest_ready();

    nxt_list_node_t *node = current_tcb->ready_node.next;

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
        nxt_list_t *queue = &ready_list[p];

        if (queue->head == NULL)
            continue;

        /* Different priority */
        if ((current_tcb == NULL) ||
            (current_tcb->priority != p))
        {
            return NXT_CONTAINER_OF(
                queue->head,
                nxt_tcb_t,
                ready_node);
        }

        /* Same priority */
        nxt_list_node_t *node = current_tcb->ready_node.next;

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
    if (current_tcb == NULL)
        return;

    nxt_list_t *queue = &ready_list[current_tcb->priority];

    if (queue->size <= 1)
        return;

    nxt_list_remove(queue, &current_tcb->ready_node);

    nxt_list_push_back(queue, &current_tcb->ready_node);
}

__attribute__((naked)) void SVC_Handler(void)
{
    __asm volatile(
        "tst lr, #4        \n"
        "ite eq            \n"
        "mrseq r0, msp     \n"
        "mrsne r0, psp     \n"

        /* r0 = stack frame pointer */
        "b nxt_svc_handler_c \n"
    );
}

__attribute__((naked)) void PendSV_Handler(void)
{
    __asm volatile(
        /* -----------------------------------------------------
         * 1. Save context of CURRENT task
         * ----------------------------------------------------- */

        "mrs r0, psp                      \n" /* r0 = PSP */

        "stmdb r0!, {r4-r11}             \n" /* save callee regs */

        /* Save updated PSP into current TCB */
        "ldr r1, =nxt_current_tcb        \n"
        "ldr r2, [r1]                    \n" /* r2 = current_tcb */
        "str r0, [r2]                    \n" /* tcb->sp = r0 */

        /* -----------------------------------------------------
         * 2. Load NEXT task context
         * ----------------------------------------------------- */

        "ldr r1, =nxt_next_tcb           \n"
        "ldr r2, [r1]                    \n" /* r2 = next_tcb */

        "ldr r0, [r2]                    \n" /* r0 = next_tcb->sp */

        /* restore r4-r11 */
        "ldmia r0!, {r4-r11}             \n"

        /* update PSP */
        "msr psp, r0                     \n"

        /* -----------------------------------------------------
         * 3. Switch current task pointer
         * ----------------------------------------------------- */

        "ldr r1, =nxt_current_tcb        \n"
        "ldr r0, =nxt_next_tcb           \n"
        "ldr r0, [r0]                    \n"
        "str r0, [r1]                    \n"

        /* -----------------------------------------------------
         * 4. Return to thread mode using PSP
         * ----------------------------------------------------- */

        "mov lr, #0xFFFFFFFD             \n"
        "bx lr                           \n"
    );
}