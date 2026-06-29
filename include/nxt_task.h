#ifndef NXT_TASK_H
#define NXT_TASK_H

#include <stdint.h>

#ifndef NXT_MAX_TASKS
#define NXT_MAX_TASKS 10
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NXT_TASK_READY = 0,
    NXT_TASK_RUNNING,
    NXT_TASK_BLOCKED
} nxt_task_state_t;

typedef struct {
    uint32_t *sp;
    uint32_t *stack_base;
    uint32_t stack_size;

    nxt_task_state_t state;

    uint32_t priority;
} nxt_tcb_t;

void nxt_task_create(nxt_tcb_t *tcb,
                     void (*task_func)(void),
                     uint32_t *stack,
                     uint32_t stack_size);

#ifdef __cplusplus
}
#endif

#endif