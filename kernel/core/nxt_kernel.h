#ifndef NXT_KERNEL_H
#define NXT_KERNEL_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_tcb.h"
#include "nxt_kernel_status.h"
#include "nxt_syscall.h"

/* =========================================================
 * Kernel API
 * ========================================================= */

void nxt_kernel_init(void);
void nxt_kernel_start(void);

nxt_kernel_status_t nxt_kernel_task_create(nxt_syscall_req_t *req);

bool nxt_task_add(nxt_tcb_t *tcb);

void nxt_task_yield(void);

nxt_tcb_t* nxt_kernel_get_current_task(void);

/* SysTick hook */
void nxt_kernel_tick(void);
// void nxt_kernel_delay(uint32_t ticks);
// void nxt_task_suspend(nxt_tcb_t *task);
// void nxt_task_resume(nxt_tcb_t *task);

/* Critical section */
// uint32_t nxt_enter_critical(void);
// void     nxt_exit_critical(uint32_t state);

void nxt_set_kernel_running(void);
bool nxt_is_kernel_running(void);

/* Syscall test */
// nxt_kernel_status_t  nxt_syscall_test(void);
#endif