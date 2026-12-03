/******************************************************************************
 * @file    nxt_tcb.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Internal task-control-block representation.
 *
 * @details
 * Defines task lifecycle and wait states plus the intrusive TCB shared by the
 * scheduler, synchronization objects, timeout manager, syscall layer, context
 * switch port, object registry, and CPU statistics subsystem.
 *
 * @note
 * stack_size is stored in 32-bit words. Embedded list nodes may be linked into
 * different subsystem-owned lists according to the task state.
 *
 * @warning
 * The port assembly depends on the saved stack pointer being the first member
 * of nxt_tcb_t. Changing layout or field meaning requires auditing all context
 * switching and scheduler code.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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
/** @brief Scheduler-visible task lifecycle states. */
typedef enum
{
    NXT_TASK_READY = 0, /**< Linked in a READY queue and eligible to run. */
    NXT_TASK_RUNNING, /**< Current task; remains linked in its READY queue. */
    NXT_TASK_BLOCKED, /**< Waiting on a kernel object or synchronization event. */
    NXT_TASK_DELAYED, /**< Waiting for an absolute wake tick. */
    NXT_TASK_SUSPENDED, /**< Explicitly removed from runnable scheduling. */
    NXT_TASK_SLEEPING, /**< Reserved sleeping state; currently unused. */
    NXT_TASK_DELETED, /**< Removed from scheduler participation. */
} nxt_task_state_t;

/** @brief Object-specific wait reason associated with a blocked task. */
typedef enum
{
    NXT_WAIT_STATE_IDLE = 0, /**< No object wait is active. */
    NXT_WAIT_STATE_MUTEX_WAITING, /**< Waiting to acquire a mutex. */
    NXT_WAIT_STATE_EVENT_FLAGS_WAITING, /**< Waiting for event-bit criteria. */
    NXT_WAIT_STATE_SEMAPHORE_WAITING, /**< Waiting to acquire a semaphore. */
} nxt_wait_state_t;

/* Forward declaration */
struct nxt_list_node;


/* =========================================================
 * Task Control Block (TCB)
 * Intrusive design for RTOS lists
 * ========================================================= */
/**
 * @brief Complete kernel task control block.
 *
 * @warning Storage must remain valid for the task lifetime and must not be
 * copied or moved after its intrusive nodes are linked into kernel lists.
 */
typedef struct nxt_tcb
{
    /* -----------------------------------------------------
     * Stack management
     * ----------------------------------------------------- */
    uint32_t *sp; /**< Saved process stack pointer; required as first member. */
    uint32_t *stack_base; /**< Lowest address of caller-owned stack storage. */
    uint32_t  stack_size; /**< Stack capacity in 32-bit words. */

    /* Stack Protection */
    uint32_t stack_watermark; /**< Lowest saved stack-pointer address observed. */
    // uint32_t stack_magic_top;     // canary (optional)
    // uint32_t stack_magic_bottom;  // canary (optional)

    /* -----------------------------------------------------
     * Scheduling state
     * ----------------------------------------------------- */
    nxt_task_state_t state; /**< Current scheduler lifecycle state. */
    uint32_t         priority; /**< Scheduler priority; higher values rank higher. */

    /* -----------------------------------------------------
     * TIME SLICING (RR + PREEMPTION)
     * ----------------------------------------------------- */
    uint32_t time_slice; /**< Remaining round-robin quantum in ticks. */
    uint32_t time_quota; /**< Quantum reload value in ticks. */

    /* -----------------------------------------------------
     * DELAY / SLEEP SUPPORT
     * ----------------------------------------------------- */
    uint32_t wake_tick; /**< Absolute tick used while state is DELAYED. */

    /*----------------------------------------------------------
     * Real-Time Scheduling
     *---------------------------------------------------------*/
    uint32_t release_time; /**< Release time of the current real-time job. */
    uint32_t relative_deadline; /**< Job deadline relative to release. */
    uint32_t absolute_deadline; /**< Absolute deadline used by EDF policy. */
    uint32_t period; /**< Task period used by RMS and EDF policies. */
    uint32_t execution_time; /**< Configured worst-case execution time. */
    uint32_t remaining_budget; /**< Remaining execution budget. */

    /* -----------------------------------------------------
     * Intrusive list nodes (EMBEDDED - correct RTOS design)
     * ----------------------------------------------------- */
    nxt_list_node_t ready_node; /**< Membership in a priority READY queue. */
    nxt_list_node_t delay_node; /**< Membership in the scheduler delay list. */
    nxt_list_node_t event_node; /**< Reserved event-list node; currently unused. */
    nxt_list_node_t suspended_node; /**< Membership in the suspended list. */
    nxt_list_node_t timeout_node; /**< Legacy/reserved timeout node. */

    /* -----------------------------------------------------
     * Kernel object wait support
     * ----------------------------------------------------- */
    nxt_list_node_t       wait_node; /**< Membership in an object's wait queue. */
    void                 *wait_object; /**< Object currently blocking this task. */
    nxt_wait_state_t      wait_state; /**< Current object-specific wait reason. */
    nxt_kernel_status_t   wait_result; /**< Completion result supplied on wakeup. */
    uint32_t mutexes_held; /**< Number of mutexes owned by this task. */
    nxt_syscall_req_t    *pending_syscall; /**< Stack-resident blocked syscall request. */
    nxt_timeout_t         timeout; /**< Embedded timeout registration object. */

    /* Generic wait context */
    uint32_t              wait_value; /**< Matched/result object-specific value. */
    uint32_t              wait_option; /**< Object-specific wait option bitmap. */
    uint32_t              wait_flags; /**< Requested event/object flag mask. */

    /* -----------------------------------------------------
     * CPU statistics
     * ----------------------------------------------------- */
    nxt_task_cpu_stats_t cpu_stats; /**< Per-task runtime accounting. */

    /* -----------------------------------------------------
     * Object Info
     * ----------------------------------------------------- */
    nxt_object_header_t  obj_header; /**< Identity, ownership, permissions, and name. */
} nxt_tcb_t;

/* =========================================================
 * Stack initialization helper (implemented in kernel)
 * ========================================================= */
/**
 * @brief Legacy stack-initialization declaration.
 * @param[in] stack_top One-past-end stack pointer.
 * @param[in] task_entry Task entry function.
 * @return Initial saved stack pointer.
 * @warning No implementation or call site exists in the repository. Task
 * creation uses a private three-argument helper instead.
 */
uint32_t* nxt_stack_init(uint32_t *stack_top, void (*task_entry)(void));

#endif /* NXT_TCB_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
