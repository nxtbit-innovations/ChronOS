/**
 * =========================================================
 * NxtCore-SRT
 * CPU Statistics Implementation
 * =========================================================
 */

#include "nxt_cpu_stats.h"
#include "nxt_tcb.h"
#include "stm32f401xe.h"
#include "core_cm4.h"

/* =========================================================
 * GLOBAL SYSTEM STATE
 * ========================================================= */
static volatile nxt_system_cpu_stats_t g_sys_stats;

/* Last cycle snapshot for system accounting */
static uint32_t g_last_cycle = 0;

/* =========================================================
 * INTERNAL: get cycle counter safely
 * ========================================================= */
static inline uint32_t cpu_get_cycles(void)
{
    return DWT->CYCCNT;
}

/* =========================================================
 * INIT
 * ========================================================= */
void nxt_cpu_stats_init(void)
{
    /* Enable DWT cycle counter */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    g_last_cycle = 0;

    g_sys_stats.total_cycles = 0;
    g_sys_stats.idle_cycles = 0;
    g_sys_stats.context_switches = 0;
    g_sys_stats.cpu_usage_permille = 0;
}

/* =========================================================
 * TASK SWITCH OUT
 * ========================================================= */
void nxt_cpu_stats_task_switch_out(struct nxt_tcb *tcb)
{
    if (!tcb) return;

    uint32_t now = cpu_get_cycles();
    uint32_t delta = now - tcb->cpu_stats.last_start_cycle;

    tcb->cpu_stats.runtime_cycles += delta;

    if (delta > tcb->cpu_stats.max_slice_cycles)
        tcb->cpu_stats.max_slice_cycles = delta;

    if (tcb->cpu_stats.min_slice_cycles == 0 ||
        delta < tcb->cpu_stats.min_slice_cycles)
        tcb->cpu_stats.min_slice_cycles = delta;

    g_sys_stats.total_cycles += delta;
}

/* =========================================================
 * TASK SWITCH IN
 * ========================================================= */
void nxt_cpu_stats_task_switch_in(struct nxt_tcb *tcb)
{
    if (!tcb) return;

    tcb->cpu_stats.last_start_cycle = cpu_get_cycles();
    tcb->cpu_stats.context_switch_count++;

    g_sys_stats.context_switches++;
}

/* =========================================================
 * IDLE TASK TRACKING
 * ========================================================= */
void nxt_cpu_stats_idle_tick(void)
{
    uint32_t now = cpu_get_cycles();
    uint32_t delta = now - g_last_cycle;

    g_sys_stats.idle_cycles += delta;
    g_sys_stats.total_cycles += delta;

    g_last_cycle = now;
}

/* =========================================================
 * SYSTEM SNAPSHOT
 * ========================================================= */
void nxt_cpu_stats_get_system(nxt_system_cpu_stats_t *out)
{
    if (!out) return;

    *out = g_sys_stats;

    /* CPU usage = (total - idle) / total */
    if (g_sys_stats.total_cycles > 0)
    {
        uint64_t active = g_sys_stats.total_cycles - g_sys_stats.idle_cycles;

        out->cpu_usage_permille =
            (uint32_t)((active * 1000ULL) / g_sys_stats.total_cycles);
    }
}