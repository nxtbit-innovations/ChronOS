#include <stdint.h>
#include "nxt_port.h"

#define SCB_ICSR_PENDSVSET_Msk (1UL << 28)

void nxt_trigger_context_switch(void)
{
    (*(volatile uint32_t *)0xE000ED04) = SCB_ICSR_PENDSVSET_Msk;
}