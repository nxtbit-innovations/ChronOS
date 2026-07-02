#ifndef NXT_TASK_H
#define NXT_TASK_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_tcb.h"

/* =========================================================
 * Task API
 * ========================================================= */

/* Create a task stack + initialize context */
bool nxt_task_create(
    nxt_tcb_t *tcb,
    void (*entry)(void *),
    void *arg,
    uint32_t *stack_mem,
    uint32_t stack_size_words
);

/* Initialize stack frame (architecture specific hook) */
uint32_t* nxt_task_init_stack(
    uint32_t *stack_top,
    void (*entry)(void *),
    void *arg
);

#endif