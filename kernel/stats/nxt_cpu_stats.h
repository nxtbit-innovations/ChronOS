/**
 * =========================================================
 * NxtCore-SRT
 * CPU Statistics Module
 *
 * Purpose:
 *  - Per-task CPU usage tracking
 *  - System CPU load estimation
 *  - Context switch profiling
 *  - Debug + performance analysis
 *
 * Design:
 *  - Uses Cortex-M4 DWT cycle counter
 *  - Zero dynamic allocation
 *  - Embedded inside TCB
 * =========================================================
 */

#ifndef NXT_CPU_STATS_H
#define NXT_CPU_STATS_H

#include <stdint.h>
#include <stdbool.h>

/* Forward declaration */
struct nxt_tcb;

/* =========================================================
 * PER-TASK CPU STATISTICS
 * ========================================================= */
typedef struct nxt_task_cpu_stats_t
{
    /* Total CPU cycles spent executing this task */
    uint64_t runtime_cycles;

    /* Last cycle counter snapshot when task started */
    uint32_t last_start_cycle;

    /* Number of times this task was scheduled */
    uint32_t context_switch_count;

    /* Peak execution slice observed */
    uint32_t max_slice_cycles;

    /* Minimum execution slice observed */
    uint32_t min_slice_cycles;

} nxt_task_cpu_stats_t;

/* =========================================================
 * SYSTEM CPU STATISTICS
 * ========================================================= */
typedef struct nxt_system_cpu_stats_t
{
    /* Total system cycles since boot */
    uint64_t total_cycles;

    /* Idle task cycles */
    uint64_t idle_cycles;

    /* System context switches */
    uint32_t context_switches;

    /* CPU usage percentage (0–1000 = 0.0%–100.0%) */
    uint32_t cpu_usage_permille;

} nxt_system_cpu_stats_t;

/* =========================================================
 * API
 * ========================================================= */
void nxt_cpu_stats_init(void);

/* Called by scheduler */
void nxt_cpu_stats_task_switch_in(struct nxt_tcb *tcb);
void nxt_cpu_stats_task_switch_out(struct nxt_tcb *tcb);

/* Idle task hook */
void nxt_cpu_stats_idle_tick(void);

/* System query */
void nxt_cpu_stats_get_system(nxt_system_cpu_stats_t *out);

#endif