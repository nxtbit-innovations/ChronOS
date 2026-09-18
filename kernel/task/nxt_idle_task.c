/**
 * ============================================================================
 * @file    nxt_idle_task.c
 * @brief   NxtCore-SRT Internal Idle Task
 * ============================================================================
 */

#include "nxt_idle_task.h"

#include "nxt_task.h"
#include "nxt_cpu_stats.h"
#include "nxt_api.h"
#include "nxt_trace.h"
#include "nxt_port.h"

/*----------------------------------------------------------------------------
 * Internal Kernel Objects
 *---------------------------------------------------------------------------*/

/**
 * @brief Idle task control block.
 */
static nxt_tcb_t g_idle_tcb;

/**
 * @brief Idle task stack.
 */
static uint32_t g_idle_stack[NXT_IDLE_STACK_SIZE];

/*----------------------------------------------------------------------------
 * Internal Idle Task
 *---------------------------------------------------------------------------*/

/**
 * @brief Kernel idle thread.
 *
 * This task never blocks and is always ready.
 * It executes whenever no other task is runnable.
 */
static void nxt_idle_task(void *arg)
{
    (void)arg;

    while (1)
    {
        /*--------------------------------------------------------------
         * CPU runtime statistics
         *-------------------------------------------------------------*/
        nxt_cpu_stats_idle_tick();

        /*--------------------------------------------------------------
         * Optional user hook
         *-------------------------------------------------------------*/
        nxt_idle_hook();

        /*--------------------------------------------------------------
         * Event Trace
         *-------------------------------------------------------------*/
#if CONFIG_NXT_TRACE_ENABLE
        nxt_trace_flush();
#endif

        /*--------------------------------------------------------------
         * Future extensions
         *-------------------------------------------------------------*/

        // nxt_port_wfi();
        /*
         * Deferred task cleanup
         * Deferred ISR processing
         * Background memory cleanup
         * Watchdog service
         * Background diagnostics
         */
    }
}

/*----------------------------------------------------------------------------
 * Create Idle Task
 *---------------------------------------------------------------------------*/
nxt_kernel_status_t
nxt_idle_task_create(void)
{
    return __nxt_internal_task_create(
        &g_idle_tcb,
        nxt_idle_task,
        NULL,
        "Idle Task",
        g_idle_stack,
        NXT_IDLE_STACK_SIZE,
        NXT_IDLE_PRIORITY,
        NXT_PRIV_KERNEL,
        NXT_PERM_ALL
    );
}

/*----------------------------------------------------------------------------
 * Get Idle Task
 *---------------------------------------------------------------------------*/
nxt_tcb_t *
nxt_idle_task_get_tcb(void)
{
    return &g_idle_tcb;
}

/*----------------------------------------------------------------------------
 * Weak User Hook
 *---------------------------------------------------------------------------*/

__attribute__((weak))
void nxt_idle_hook(void)
{
    /*
     * User may override.
     */
}