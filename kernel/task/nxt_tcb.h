#ifndef NXT_TCB_H
#define NXT_TCB_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "nxt_list.h"
#include "nxt_cpu_stats.h"
#include "nxt_object.h"
#include "nxt_syscall.h"
#include "nxt_timeout.h"

/* =========================================================
 * Task State
 * ========================================================= */
typedef enum
{
    NXT_TASK_READY = 0,
    NXT_TASK_RUNNING,
    NXT_TASK_BLOCKED,
    NXT_TASK_DELAYED,
    NXT_TASK_SUSPENDED,
    NXT_TASK_SLEEPING,
    NXT_TASK_DELETED,
} nxt_task_state_t;

typedef enum
{
    NXT_WAIT_STATE_IDLE = 0,
    NXT_WAIT_STATE_MUTEX_WAITING,
    NXT_WAIT_STATE_EVENT_FLAGS_WAITING,
    NXT_WAIT_STATE_SEMAPHORE_WAITING,
} nxt_wait_state_t;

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

    /*----------------------------------------------------------
     * Real-Time Scheduling
     *---------------------------------------------------------*/
    uint32_t release_time;      /* Release time of current job. */
    uint32_t relative_deadline; /* Relative deadline. */
    uint32_t absolute_deadline; /* Absolute deadline. EDF scheduler uses this field. */
    uint32_t period;            /* Task execution period. RMS/ EDF */
    uint32_t execution_time;    /* Worst-case execution time. */
    uint32_t remaining_budget;  /* Remaining execution budget. */

    /* -----------------------------------------------------
     * Intrusive list nodes (EMBEDDED - correct RTOS design)
     * ----------------------------------------------------- */
    nxt_list_node_t ready_node;
    nxt_list_node_t delay_node;
    nxt_list_node_t event_node;
    nxt_list_node_t suspended_node;
    nxt_list_node_t timeout_node;

    /* -----------------------------------------------------
     * Kernel object wait support
     * ----------------------------------------------------- */
    nxt_list_node_t       wait_node;         /* List node inserted into object wait queue */
    void                 *wait_object;       /* Object currently blocking this task */
    nxt_wait_state_t      wait_state;        /* Current blocking/wait state */
    nxt_kernel_status_t   wait_result;       /* Result returned after wakeup. */
    nxt_syscall_req_t    *pending_syscall;   /* Pending syscall */
    nxt_timeout_t         timeout;           /* Timeout handler */

    /* Generic wait context */
    uint32_t              wait_value;        /* Requested object-specific value */
    uint32_t              wait_option;       /* Wait options */
    uint32_t              wait_flags;        /* Wait falgs */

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