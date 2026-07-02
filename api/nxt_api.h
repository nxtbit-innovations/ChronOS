#ifndef NXT_API_H
#define NXT_API_H

#include <stdint.h>
#include "nxt_syscall.h"

int nxt_delay(uint32_t ms);
int nxt_task_suspend(uint32_t task_id);
int nxt_task_resume(uint32_t task_id);

#endif