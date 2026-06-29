#include <stdint.h>
#include "nxt_scheduler.h"
#include "nxt_port.h"

volatile uint32_t nxt_tick = 0;

void SysTick_Handler(void)
{
    nxt_tick++;
    nxt_scheduler_schedule();
    nxt_trigger_context_switch();
}