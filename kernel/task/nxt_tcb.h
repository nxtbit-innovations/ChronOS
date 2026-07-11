#ifndef NXT_TCB_H
#define NXT_TCB_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "nxt_list.h"
#include "nxt_cpu_stats.h"
#include "nxt_object.h"

/* =========================================================
 * Task State
 * ========================================================= */
typedef enum
{
    NXT_TASK_READY = 0,
    NXT_TASK_RUNNING,
    NXT_TASK_BLOCKED,
    NXT_TASK_SUSPENDED,
    NXT_TASK_SLEEPING,
    NXT_TASK_DELETED,
} nxt_task_state_t;

/* Forward declaration */
struct nxt_list_node;

/* =========================================================
 * Task Control Block (TCB)
 * Intrusive design for RTOS lists
 * ========================================================= */
typedef struct nxt_tcb
{
    /* -----------------------------------------------------
     * Stack management
     * ----------------------------------------------------- */
    uint32_t *sp;            // current stack pointer (PSP)
    uint32_t *stack_base;    // bottom of stack (for overflow check)
    uint32_t  stack_size;    // size in words or bytes (define consistently)

    /* Stack Protection */
    uint32_t stack_watermark;     // lowest SP seen
    // uint32_t stack_magic_top;     // canary (optional)
    // uint32_t stack_magic_bottom;  // canary (optional)

    /* -----------------------------------------------------
     * Scheduling state
     * ----------------------------------------------------- */
    nxt_task_state_t state;
    uint32_t         priority;

    /* -----------------------------------------------------
     * TIME SLICING (RR + PREEMPTION)
     * ----------------------------------------------------- */
    uint32_t time_slice;         // remaining ticks
    uint32_t time_quota;         // reload value

    /* -----------------------------------------------------
     * DELAY / SLEEP SUPPORT
     * ----------------------------------------------------- */
    uint32_t wake_tick;

    /* -----------------------------------------------------
     * Intrusive list nodes (EMBEDDED - correct RTOS design)
     * ----------------------------------------------------- */
    nxt_list_node_t ready_node;
    nxt_list_node_t delay_node;
    nxt_list_node_t event_node;
    nxt_list_node_t suspended_node;

    /* -----------------------------------------------------
     * Kernel object wait support
     * ----------------------------------------------------- */
    nxt_list_node_t wait_node;       /* List node inserted into object wait queue */
    void *wait_object;               /* Object currently blocking this task */
    uint32_t wait_timeout;           /* Timeout info */
    nxt_kernel_status_t wait_result; /* Result returned after wakeup. */
    /* -----------------------------------------------------
     * CPU statistics
     * ----------------------------------------------------- */
    nxt_task_cpu_stats_t cpu_stats;

    /* -----------------------------------------------------
     * Object Info
     * ----------------------------------------------------- */
    nxt_object_header_t  obj_header;
} nxt_tcb_t;

/* =========================================================
 * Stack initialization helper (implemented in kernel)
 * ========================================================= */
uint32_t* nxt_stack_init(uint32_t *stack_top, void (*task_entry)(void));

#endif /* NXT_TCB_H */