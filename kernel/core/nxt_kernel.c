#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_port.h"
#include "nxt_api.h"
#include "stm32f401xe.h"

/* =========================================================
 * INTERNAL STATE
 * ========================================================= */

static volatile uint32_t critical_nesting = 0;
static volatile uint32_t nxt_tick = 0;

/* =========================================================
 * INIT
 * ========================================================= */

void nxt_kernel_init(void)
{
    nxt_scheduler_init();
    nxt_port_init();   // PendSV priority setup, etc.
}

/* =========================================================
 * START KERNEL (FIRST TASK LAUNCH)
 * ========================================================= */

void nxt_kernel_start(void)
{
    nxt_scheduler_start();

    if (nxt_scheduler_get_current() == NULL)
    {
        return;
    }

    // __disable_irq();
    __DSB();
    __ISB();

    nxt_svc_start_bootstrap();

    while (1)
    {
        /* Should never return */
    }
}

/* =========================================================
 * TASK API
 * ========================================================= */

bool nxt_task_add(nxt_tcb_t *tcb)
{
    return nxt_scheduler_add_task(tcb);
}

/* =========================================================
 * YIELD
 * ========================================================= */

void nxt_task_yield(void)
{
    nxt_scheduler_schedule();
}

/* =========================================================
 * CURRENT TASK
 * ========================================================= */

nxt_tcb_t* nxt_kernel_get_current_task(void)
{
    return nxt_scheduler_get_current();
}

/* =========================================================
 * TICK (SysTick)
 * ========================================================= */

void nxt_kernel_tick(void)
{
    nxt_tick++;

    nxt_scheduler_update_delays(nxt_tick);
    nxt_scheduler_schedule();
}

/* =========================================================
 * DELAY
 * ========================================================= */
void nxt_kernel_delay(uint32_t ticks)
{
    if (ticks == 0) return;

    nxt_scheduler_block_current_task(ticks + nxt_tick);
}

/* =========================================================
 * TASK SUSPEND
 * ========================================================= */
void nxt_task_suspend(nxt_tcb_t *task)
{
    if (task == NULL){
        task = nxt_scheduler_get_current();
    }
    
    nxt_scheduler_suspend_task(task);
}

/* =========================================================
 * TASK RESUME
 * ========================================================= */
void nxt_task_resume(nxt_tcb_t *task)
{
    nxt_scheduler_resume_task(task);
}


/* =========================================================
 * CRITICAL SECTION
 * ========================================================= */

uint32_t nxt_enter_critical(void)
{
    uint32_t primask;

    __asm volatile ("mrs %0, primask" : "=r"(primask));
    __asm volatile ("cpsid i");

    critical_nesting++;
    return primask;
}

void nxt_exit_critical(uint32_t state)
{
    if (--critical_nesting == 0)
    {
        __asm volatile ("msr primask, %0" :: "r"(state));
    }
}

/* Syscall test */
nxt_kernel_status_t  nxt_syscall_test(void){
    return NXT_KERNEL_UNSUPPORTED;
}