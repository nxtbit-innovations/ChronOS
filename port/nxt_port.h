#ifndef NXT_PORT_H
#define NXT_PORT_H

#include <stdint.h>

void nxt_port_init(void);

void nxt_trigger_context_switch(void);

/* First task start (low-level context restore) */
__attribute__((naked)) void nxt_start_first_task(void);

#endif
