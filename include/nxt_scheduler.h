#ifndef NXT_SCHEDULER_H
#define NXT_SCHEDULER_H

#include <stdint.h>
#include <stdbool.h>
#include "nxt_task.h"

#ifdef __cplusplus
extern "C" {
#endif

void nxt_scheduler_init(void);
bool nxt_scheduler_add_task(nxt_tcb_t *tcb);
void nxt_scheduler_start(void);
void nxt_scheduler_schedule(void);

volatile uint32_t *nxt_scheduler_get_current_sp(void);
volatile uint32_t *nxt_scheduler_get_next_sp(void);

#ifdef __cplusplus
}
#endif

#endif