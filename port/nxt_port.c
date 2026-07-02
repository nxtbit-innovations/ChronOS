#include "nxt_port.h"
#include "nxt_scheduler.h"

#include "stm32f401xe.h"
#include "core_cm4.h"


/* =========================================================
 * PORT INIT (CMSIS way)
 * ========================================================= */

void nxt_port_init(void)
{
    /* Set PendSV to lowest priority */
    NVIC_SetPriority(PendSV_IRQn, (1U << __NVIC_PRIO_BITS) - 1U);

    /* Ensure SysTick lower than PendSV if used */
    NVIC_SetPriority(SysTick_IRQn, 0xFE);
}

/* =========================================================
 * TRIGGER CONTEXT SWITCH (PendSV)
 * ========================================================= */

void nxt_trigger_context_switch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
}

/* =========================================================
 * START FIRST TASK
 * =========================================================
 * Restores PSP and returns to thread mode
 * ========================================================= */

__attribute__((naked)) void nxt_start_first_task(void)
{
    __asm volatile(
        /* Get current TCB */
        "bl nxt_scheduler_get_current\n"

        /* R0 = TCB pointer */
        "ldr r1, [r0]\n"              /* r1 = tcb->sp */

        /* Set PSP */
        "msr psp, r1\n"

        /* Switch to PSP, unprivileged thread mode */
        "movs r0, #2\n"
        "msr CONTROL, r0\n"
        "isb\n"

        /* Exception return to thread mode using PSP */
        "ldr r0, =0xFFFFFFFD\n"
        "mov lr, r0\n"
        "bx lr\n"
    );
}

