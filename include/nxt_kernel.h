#ifndef NXT_KERNEL_H
#define NXT_KERNEL_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_config.h"
#include "nxt_task.h"

#ifdef __cplusplus
extern "C" {
#endif

void nxt_kernel_init(void);
void nxt_kernel_start(void);
bool nxt_task_add(nxt_tcb_t *tcb);
void nxt_task_yield(void);

#ifdef __cplusplus
}
#endif

#endif