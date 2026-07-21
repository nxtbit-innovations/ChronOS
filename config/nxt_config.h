#pragma once
#include "nxt_scheduler_policy.h"

/* Maximum number of tasks */
#define NXT_MAX_TASKS   4

/* Stack size for each task */
#define NXT_STACK_SIZE  256



/* =========================================================
 * Scheduler Policy Selection
 * ========================================================= */
// #define NXT_CONFIG_SCHEDULER_POLICY     NXT_SCHED_POLICY_PRIORITY_RR
#define NXT_CONFIG_SCHEDULER_POLICY    NXT_SCHED_POLICY_EDF

/* Scheduler Mode */
#define NXT_CONFIG_PREEMPTIVE              1

/* Round Robin for equal priority tasks */
// #define NXT_CONFIG_ROUND_ROBIN            1

/* Time slice (SysTick count) */
#define NXT_CONFIG_TIME_SLICE_TICKS      10U

/* Number of priorities */
#define NXT_CONFIG_MAX_PRIORITY           8U

/* Enable idle task */
#define NXT_CONFIG_USE_IDLE_TASK          1