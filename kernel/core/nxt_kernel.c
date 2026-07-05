#include "nxt_kernel.h"
#include "nxt_scheduler.h"
#include "nxt_port.h"
#include "nxt_api.h"
#include "stm32f401xe.h"
#include "nxt_task.h"
#include "nxt_debug.h"
#include "nxt_cpu_stats.h"
#include "nxt_idle_task.h"
#include "nxt_api_section.h"

/* =========================================================
 * INTERNAL KERNEL STATE
 * ========================================================= */

static volatile uint32_t critical_nesting = 0;
static volatile uint32_t nxt_tick = 0;

static bool g_nxt_kernel_running = false;


/* =========================================================
 * KERNEL INIT
 * ========================================================= */
NXT_SECTION_KERNEL
void nxt_kernel_init(void)
{
    nxt_scheduler_init();
    nxt_cpu_stats_init();
    nxt_port_init();   // PendSV priority setup, etc.

    nxt_idle_task_create();
    g_nxt_kernel_running = false;
}

/* =========================================================
 * START KERNEL (FIRST TASK LAUNCH)
 * ========================================================= */
NXT_SECTION_KERNEL
void nxt_kernel_start(void)
{
    nxt_scheduler_start();

    if (nxt_scheduler_get_current() == NULL){
        while(1)
        {
            /* Should never return */
        }
    }
}


/* =========================================================
 * TASK MANAGEMENT
 * ========================================================= */
/* =========================================================
 * TASK CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_create(nxt_syscall_req_t *req)
{
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    nxt_task_create_params_t *params =
        (nxt_task_create_params_t *)req->args.a;

    if (params == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (params->entry == NULL || params->stack == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    return __nxt_internal_task_create(
        params->tcb,
        params->entry,
        params->arg,
        params->stack,
        params->stack_size_words,
        params->priority
    );
}

/* =========================================================
 * TASK DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_delete(nxt_syscall_req_t *req){
    return NXT_KERNEL_UNSUPPORTED;
}

/* =========================================================
 * TASK SUSPEND
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_suspend(nxt_syscall_req_t *req){
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_tcb_t *tcb = (nxt_tcb_t *)req->args.a;

    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    /*validate task state here later */
    nxt_scheduler_suspend_task(tcb);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK RESUME
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_resume(nxt_syscall_req_t *req){
    nxt_kernel_status_t status;
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_tcb_t *tcb = (nxt_tcb_t *)req->args.a;

    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    /*validate task state here later */
    nxt_scheduler_resume_task(tcb);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK YIELD
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_yield(nxt_syscall_req_t *req){

    (void)req;
    nxt_scheduler_schedule();
    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK DELAY
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_task_delay(nxt_syscall_req_t *req){
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    uint32_t ticks = req->args.a;

    if (ticks == 0)
        return NXT_KERNEL_OK;

    uint32_t wake_time = nxt_tick + ticks;

    nxt_scheduler_block_current_task(wake_time);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * DEFAULT
 * ========================================================= */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_default(nxt_syscall_req_t *req){
    return NXT_KERNEL_UNSUPPORTED;
}

/* =========================================================
 * SYSTEM TICK
 * ========================================================= */
NXT_SECTION_KERNEL
void nxt_kernel_tick(void)
{
    uint32_t state = nxt_kernel_enter_critical();

    nxt_tick++;
    nxt_debug_event(NXT_EVT_TICK, nxt_tick, 0);
    nxt_scheduler_update_delays(nxt_tick);
    nxt_scheduler_update_time_slice();

    nxt_kernel_exit_critical(state);
}

/* =========================================================
 * CRITICAL SECTION
 * ========================================================= */
/* =========================================================
 * CRITICAL SECTION ENTER
 * ========================================================= */
NXT_SECTION_KERNEL
uint32_t nxt_kernel_enter_critical(void)
{
    uint32_t primask;

    __asm volatile ("mrs %0, primask" : "=r"(primask));
    __asm volatile ("cpsid i");

    critical_nesting++;
    return primask;
}

/* =========================================================
 * CRITICAL SECTION EXIT
 * ========================================================= */
NXT_SECTION_KERNEL
void nxt_kernel_exit_critical(uint32_t state)
{
    if (--critical_nesting == 0)
    {
        __asm volatile ("msr primask, %0" :: "r"(state));
    }
}

/* =========================================================
 * KERNEL STATE CONTROL
 * ========================================================= */
/* =========================================================
 * KERNEL SET RUNNING
 * ========================================================= */
NXT_SECTION_KERNEL
void nxt_kernel_set_running(void){
    g_nxt_kernel_running = true;
}   

/* =========================================================
 * KERNEL IS RUNNING
 * ========================================================= */
NXT_SECTION_KERNEL
bool nxt_kernel_is_running(void)
{
    return g_nxt_kernel_running;
}

NXT_SECTION_KERNEL
uint32_t nxt_kernal_get_tick(void){
    return nxt_tick;
}
