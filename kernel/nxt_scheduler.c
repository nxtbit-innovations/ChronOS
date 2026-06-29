#include "nxt_scheduler.h"

#include <stdbool.h>
#include <stddef.h>

static nxt_tcb_t *task_list[NXT_MAX_TASKS];
static uint32_t task_count = 0;
volatile nxt_tcb_t *nxt_current_task = NULL;
volatile nxt_tcb_t *nxt_next_task = NULL;

volatile uint32_t *nxt_current_sp = NULL;
volatile uint32_t *nxt_next_sp = NULL;

void nxt_scheduler_init(void)
{
    task_count = 0;
    nxt_current_task = NULL;
    nxt_next_task = NULL;
    nxt_current_sp = NULL;
    nxt_next_sp = NULL;
}

bool nxt_scheduler_add_task(nxt_tcb_t *tcb)
{
    if (task_count >= NXT_MAX_TASKS || tcb == NULL)
    {
        return false;
    }

    task_list[task_count++] = tcb;
    return true;
}

void nxt_scheduler_start(void)
{
    if (task_count == 0)
    {
        return;
    }

    nxt_current_task = task_list[0];
    nxt_current_sp = nxt_current_task->sp;
    nxt_next_task = nxt_current_task;
    nxt_next_sp = nxt_current_sp;
}

void nxt_scheduler_schedule(void)
{
    if (task_count == 0)
    {
        return;
    }

    if (nxt_current_task == NULL)
    {
        nxt_next_task = task_list[0];
        nxt_next_sp = nxt_next_task->sp;
        return;
    }

    uint32_t current_index = 0;
    for (uint32_t i = 0; i < task_count; i++)
    {
        if (task_list[i] == nxt_current_task)
        {
            current_index = i;
            break;
        }
    }

    uint32_t next_index = (current_index + 1U) % task_count;
    nxt_next_task = task_list[next_index];
    nxt_next_sp = nxt_next_task->sp;
    nxt_current_task = nxt_next_task;
}

volatile uint32_t *nxt_scheduler_get_current_sp(void)
{
    return nxt_current_sp;
}

volatile uint32_t *nxt_scheduler_get_next_sp(void)
{
    return nxt_next_sp;
}
