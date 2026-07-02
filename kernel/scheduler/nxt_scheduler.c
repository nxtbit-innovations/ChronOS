#include "nxt_scheduler.h"
#include "nxt_list.h"
#include "nxt_port.h"
#include "nxt_tcb.h"
#include <stddef.h>

/* =========================================================
 * GLOBAL STATE
 * ========================================================= */

static nxt_list_t ready_list;
static nxt_list_t delay_list;
static nxt_list_t suspended_list;

static nxt_tcb_t *current_tcb = NULL;
static nxt_tcb_t *next_tcb    = NULL;

/* exposed for PendSV */
nxt_tcb_t *nxt_current_tcb = NULL;
nxt_tcb_t *nxt_next_tcb    = NULL;


/* =========================================================
 * MACRO
 * ========================================================= */

#define NXT_CONTAINER_OF(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

/* =========================================================
 * INIT
 * ========================================================= */

void nxt_scheduler_init(void)
{
    nxt_list_init(&ready_list);
    nxt_list_init(&delay_list);
    nxt_list_init(&suspended_list);

    current_tcb = NULL;
    next_tcb    = NULL;
}

/* =========================================================
 * ADD TASK
 * ========================================================= */

bool nxt_scheduler_add_task(nxt_tcb_t *tcb)
{
    if (!tcb)
        return false;

    tcb->state = NXT_TASK_READY;

    nxt_list_push_back(&ready_list, &tcb->ready_node);

    /* first task becomes current candidate */
    if (current_tcb == NULL)
        current_tcb = tcb;

    return true;
}

/* =========================================================
 * PICK NEXT TASK (ROUND ROBIN)
 * ========================================================= */

static nxt_tcb_t* pick_next_rr(void)
{
    if (ready_list.head == NULL)
        return current_tcb;

    nxt_list_node_t *node;

    if (current_tcb == NULL) {
        node  = ready_list.head;
    }
    else {
        node = current_tcb->ready_node.next;
    }

    if (node == NULL)
        node = ready_list.head;

    return NXT_CONTAINER_OF(node, nxt_tcb_t, ready_node);;
}

/* =========================================================
 * SCHEDULER CORE
 * ========================================================= */

void nxt_scheduler_schedule(void)
{
    if (ready_list.size <= 1)
        return;

    nxt_tcb_t *next = pick_next_rr();

    if (!next || next == current_tcb)
        return;

    next_tcb = next;

    nxt_current_tcb = current_tcb;
    nxt_next_tcb = next_tcb;

    current_tcb = next_tcb;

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

void nxt_scheduler_start(void)
{
    if (ready_list.size == 0)
        return;

    current_tcb = NXT_CONTAINER_OF(ready_list.head, nxt_tcb_t, ready_node);

    nxt_current_tcb = current_tcb;
    nxt_next_tcb = current_tcb;

    // nxt_start_first_task();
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

    nxt_list_remove(&ready_list, &tcb->ready_node);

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

    t->wake_tick = wake_ticks;       /* set wake time */
    t->state = NXT_TASK_BLOCKED;     /* set task state */

    nxt_list_remove(&ready_list, &t->ready_node);    /* remove from ready list */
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

    nxt_list_push_back(&ready_list, &tcb->ready_node);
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

            nxt_list_remove(&ready_list, &tcb->ready_node);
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

    nxt_list_push_back(&ready_list, &tcb->ready_node);

    nxt_scheduler_schedule();
}

void nxt_scheduler_delete_task(nxt_tcb_t *tcb)
{

}

// /* =========================================================
//  * YIELD
//  * ========================================================= */

// void nxt_task_yield(void)
// {
//     nxt_scheduler_schedule();
// }

// __attribute__((naked)) void SVC_Handler(void)
// {
//     __asm volatile(
//         /* -----------------------------------------------------
//          * Load current TCB pointer
//          * ----------------------------------------------------- */
//         "ldr r0, =nxt_current_tcb\n"
//         "ldr r0, [r0]\n"

//         /* -----------------------------------------------------
//          * Load SP from TCB->sp (offset 0)
//          * ----------------------------------------------------- */
//         "ldr r1, [r0]\n"          /* r1 = tcb->sp */

//         /* -----------------------------------------------------
//          * Restore R4-R11 from task stack
//          * ----------------------------------------------------- */
//         "ldmia r1!, {r4-r11}\n"

//         /* -----------------------------------------------------
//          * Update PSP
//          * ----------------------------------------------------- */
//         "msr psp, r1\n"

//         /* -----------------------------------------------------
//          * Switch to PSP (thread mode)
//          * ----------------------------------------------------- */
//         "movs r2, #2\n"
//         "msr control, r2\n"
//         "isb\n"

//         /* -----------------------------------------------------
//          * Return to thread mode (EXC_RETURN)
//          * ----------------------------------------------------- */
//         "ldr lr, =0xFFFFFFFD\n"
//         "bx lr\n"
//     );
// }


/* Forward declaration */
// void nxt_svc_handler_c(uint32_t *stack);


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