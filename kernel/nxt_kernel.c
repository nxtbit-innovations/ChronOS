#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_port.h"

#include <stdint.h>
#include <stddef.h>

#define SCB_SHPR3 (*(volatile uint32_t *)0xE000ED20UL)
#define PENDSV_PRIO (0xFFUL)

static inline void set_psp(uint32_t value)
{
    __asm volatile("msr psp, %0" : : "r" (value) :);
}

static inline void set_control(uint32_t value)
{
    __asm volatile("msr control, %0" : : "r" (value) : "memory");
}

static inline void isb(void)
{
    __asm volatile("isb" : : : "memory");
}

void nxt_kernel_init(void)
{
    nxt_scheduler_init();

    SCB_SHPR3 = (SCB_SHPR3 & 0x00FFFFFFUL) | (PENDSV_PRIO << 16);
}

void nxt_kernel_start(void)
{
    nxt_scheduler_start();

    volatile uint32_t *initial_sp = nxt_scheduler_get_current_sp();
    if (initial_sp == NULL)
    {
        return;
    }

    set_psp((uint32_t)initial_sp);
    set_control(0x02);
    isb();

    __asm volatile(
        "mov lr, %0\n"
        "bx lr\n"
        :: "i"(0xFFFFFFFDUL)
    );
}

bool nxt_task_add(nxt_tcb_t *tcb)
{
    return nxt_scheduler_add_task(tcb);
}

void nxt_task_yield(void)
{
    nxt_scheduler_schedule();
    nxt_trigger_context_switch();
}
