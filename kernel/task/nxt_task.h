#ifndef NXT_TASK_H
#define NXT_TASK_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_tcb.h"
#include "nxt_syscall.h"
#include "nxt_kernel_status.h"

/* =========================================================
 * Task API
 * ========================================================= */

/* Create a task stack + initialize context */
nxt_kernel_status_t __nxt_internal_task_create(
    nxt_tcb_t *tcb,
    void     (*entry)(void *),
    void      *arg,
    uint8_t   *name,
    uint32_t  *stack_mem,
    uint32_t   stack_size_words,
    uint32_t   priority,
    uint32_t   privilege,
    uint32_t   permission
);


#endif