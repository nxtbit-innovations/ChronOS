#ifndef NXT_SCHEDULER_H
#define NXT_SCHEDULER_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_tcb.h"
#include "nxt_kernel_status.h"

/* =========================================================
 * Scheduler API
 * ========================================================= */

void nxt_scheduler_init(void);

/* Add task to ready queue */
nxt_kernel_status_t nxt_scheduler_add_task(nxt_tcb_t *tcb);

/* Remove task from system */
bool nxt_scheduler_remove_task(nxt_tcb_t *tcb);

/* Core scheduler tick (RR decision) */
void nxt_scheduler_schedule(void);

/* Start first task (never returns) */
void nxt_scheduler_start(void);

/* Get current running task */
nxt_tcb_t* nxt_scheduler_get_current(void);

/* Yield from task */
void nxt_task_yield(void);

/* Context switch trigger (PendSV) */
void nxt_trigger_context_switch(void);

void nxt_scheduler_update_time_slice(void);

void nxt_scheduler_block_current_task(uint32_t wake_ticks);

void nxt_scheduler_update_delays(uint32_t cur_tick);

void nxt_scheduler_suspend_task(nxt_tcb_t *tcb);

void nxt_scheduler_resume_task(nxt_tcb_t *tcb);

nxt_tcb_t *nxt_scheduler_pick_round_robin(void);


nxt_tcb_t *nxt_scheduler_pick_priority_rr(void);

nxt_tcb_t *nxt_scheduler_pick_highest_ready(void);

void nxt_scheduler_rotate_current_priority(void);

bool nxt_scheduler_is_runing(void);
#endif