/******************************************************************************
 * @file    nxt_syscall.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   ARM SVC-based NxtCore syscall interface and request ABI.
 *
 * @details
 * Defines SVC selectors, service identifiers, permission policy bits, the
 * request block shared across the exception boundary, and user-side wrappers
 * for task, mutex, timer, and event-flag services.
 *
 * Each implemented wrapper creates a request on the calling task's stack,
 * encodes pointer arguments into 32-bit slots, executes an ARM SVC instruction,
 * and returns the raw result stored by the privileged dispatcher.
 *
 * @note
 * This interface is specific to a 32-bit ARM target and its request layout is
 * an ABI contract with the SVC handler.
 *
 * @warning
 * Task wrappers require Thread mode with interrupts enabled. Only approved
 * services support direct peripheral ISR entry.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_SYSCALL_H
#define NXT_SYSCALL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "nxt_syscall_status.h"
#include "nxt_timer.h"
#include "nxt_event_flags.h"
#include "nxt_semaphore.h"
#include "nxt_queue.h"
#include "nxt_mailbox.h"
#include "nxt_stream_buffer.h"
#include "nxt_mempool.h"
#include "nxt_cpu_stats.h"
#include "nxt_api_section.h"

/* =========================================================
 * NXT SYSCALL ABSTRACTION LAYER
 * =========================================================
 *
 * This file defines the SYSTEM CALL INTERFACE between:
 *
 *   USER SPACE  ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢  KERNEL SPACE
 *
 * It provides:
 * - SVC identifiers (hardware entry points)
 * - Syscall IDs (kernel service selector)
 * - Request ABI structure
 * - User-facing syscall wrappers
 *
 * =========================================================
 */

/** @brief No special syscall-entry policy flags. */
#define NXT_SYSCALL_FLAG_NONE             (0U)
/** @brief Allow the service before a current task exists. */
#define NXT_SYSCALL_FLAG_BOOTSTRAP        (1U << 0)
/** @brief Mark the service user-callable; enforced for runtime user tasks. */
#define NXT_SYSCALL_FLAG_USER_CALLABLE    (1U << 1)
/** @brief Mark a service kernel-only; enforced for runtime user tasks. */
#define NXT_SYSCALL_FLAG_KERNEL_ONLY      (1U << 2)
/** @brief Permit direct dispatch from a supported peripheral ISR. */
#define NXT_SYSCALL_FLAG_ISR_CALLABLE     (1U << 3)

/* =========================================================
 * SYSCALL PERMISSION FLAGS
 * =========================================================
 *
 * Each task can have a permission bitmap.
 *
 * The syscall entry defines the required permission.
 *
 * =========================================================
 */
/** @brief Requires no task capability bits. */
#define NXT_PERM_NONE                  (0U)

/** @brief Capability to delay the calling task. */
#define NXT_PERM_TASK_DELAY            (1U << 0)
/** @brief Capability to create tasks. */
#define NXT_PERM_TASK_CREATE           (1U << 1)
/** @brief Capability to request task deletion. */
#define NXT_PERM_TASK_DESTROY           (1U << 2)
/** @brief Reserved general task-control capability. */
#define NXT_PERM_TASK_CONTROL          (1U << 3)
/** @brief Reserved general system capability. */
#define NXT_PERM_SYSTEM                (1U << 4)
/** @brief Capability to suspend tasks. */
#define NXT_PERM_TASK_SUSPEND          (1U << 5)
/** @brief Capability to resume tasks. */
#define NXT_PERM_TASK_RESUME           (1U << 6)
/** @brief Capability to initialize mutexes. */
#define NXT_PERM_MUTEX_CREATE          (1U << 7)
/** @brief Capability to acquire mutexes. */
#define NXT_PERM_MUTEX_LOCK            (1U << 8)
/** @brief Capability to release mutexes. */
#define NXT_PERM_MUTEX_UNLOCK          (1U << 9)
/** @brief Capability to create software timers. */
#define NXT_PERM_TIMER_CREATE          (1U << 10)
/** @brief Capability to delete software timers. */
#define NXT_PERM_TIMER_DESTROY          (1U << 11)
/** @brief Capability to start software timers. */
#define NXT_PERM_TIMER_START           (1U << 12)
/** @brief Capability to restart software timers. */
#define NXT_PERM_TIMER_RESTART         (1U << 13)
/** @brief Capability to stop software timers. */
#define NXT_PERM_TIMER_STOP            (1U << 14)
/** @brief Capability to change software-timer periods. */
#define NXT_PERM_TIMER_CHANGE_PERIOD   (1U << 15)
/** @brief Capability to query software timers. */
#define NXT_PERM_TIMER_QUERY           (1U << 16)
/** @brief Capability to initialize event-flag objects. */
#define NXT_PERM_EVENT_FLAGS_CREATE    (1U << 17)
/** @brief Capability to set event flags. */
#define NXT_PERM_EVENT_FLAGS_SET       (1U << 18)
/** @brief Capability to clear event flags. */
#define NXT_PERM_EVENT_FLAGS_CLEAR     (1U << 19)
/** @brief Capability to query event flags. */
#define NXT_PERM_EVENT_FLAGS_QUERY     (1U << 20)
/** @brief Capability to wait for event flags. */
#define NXT_PERM_EVENT_FLAGS_WAIT      (1U << 21)
/** @brief Capability to delete event-flags objects. */
#define NXT_PERM_EVENT_FLAGS_DESTROY    (1U << 22)


/** @brief Capability to access existing semaphore services. */
#define NXT_PERM_SEMAPHORE (1U << 23)

/** @brief Capability to access existing queue services. */
#define NXT_PERM_QUEUE (1U << 24)

/** @brief Capability to access existing mailbox services. */
#define NXT_PERM_MAILBOX (1U << 25)

/** @brief Capability to access existing stream_buffer services. */
#define NXT_PERM_STREAM_BUFFER (1U << 26)

/** @brief Capability to access existing mempool services. */
#define NXT_PERM_MEMPOOL (1U << 27)

/** @brief Union of every permission bit defined by this component. */
#define NXT_PERM_ALL                    \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_CREATE           |   \
     NXT_PERM_TASK_DESTROY           |   \
     NXT_PERM_TASK_CONTROL          |   \
     NXT_PERM_SYSTEM                |   \
     NXT_PERM_TASK_SUSPEND          |   \
     NXT_PERM_TASK_RESUME           |   \
     NXT_PERM_MUTEX_CREATE          |   \
     NXT_PERM_MUTEX_LOCK            |   \
     NXT_PERM_MUTEX_UNLOCK          |   \
     NXT_PERM_TIMER_CREATE          |   \
     NXT_PERM_TIMER_START           |   \
     NXT_PERM_TIMER_RESTART         |   \
     NXT_PERM_TIMER_STOP            |   \
     NXT_PERM_TIMER_DESTROY          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT      |   \
     NXT_PERM_EVENT_FLAGS_DESTROY    |   \
     NXT_PERM_SEMAPHORE             |   \
     NXT_PERM_QUEUE                 |   \
     NXT_PERM_MAILBOX               |   \
     NXT_PERM_STREAM_BUFFER         |   \
     NXT_PERM_MEMPOOL)

/**
 * @brief Default permission bitmap assigned by the task-create wrapper.
 * @note Task creation and reserved control/system permissions are absent.
 */
#define NXT_PERM_USER_TASK              \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_DESTROY           |   \
     NXT_PERM_TASK_SUSPEND          |   \
     NXT_PERM_TASK_RESUME           |   \
     NXT_PERM_MUTEX_CREATE          |   \
     NXT_PERM_MUTEX_LOCK            |   \
     NXT_PERM_MUTEX_UNLOCK          |   \
     NXT_PERM_TIMER_START           |   \
     NXT_PERM_TIMER_RESTART         |   \
     NXT_PERM_TIMER_STOP            |   \
     NXT_PERM_TIMER_DESTROY          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT      |   \
     NXT_PERM_EVENT_FLAGS_DESTROY    |   \
     NXT_PERM_SEMAPHORE             |   \
     NXT_PERM_QUEUE                 |   \
     NXT_PERM_MAILBOX               |   \
     NXT_PERM_STREAM_BUFFER         |   \
     NXT_PERM_MEMPOOL)

/* =========================================================
 * SVC NUMBERS (HARDWARE EXCEPTION LEVEL)
 * =========================================================
 *
 * These are executed via the ARM "SVC #imm" instruction.
 * They define which kernel entry path is taken.
 */
/** @brief Immediate values decoded from ARM SVC instructions. */
typedef enum
{
    NXT_SVC_START_BOOTSTRAP = 0x30, /**< Start the scheduler and first task. */
    NXT_SVC_SYSCALL         = 0x31, /**< Dispatch the request in stacked R0. */
} nxt_svc_number_t;

/* =========================================================
 * SYSCALL IDS (KERNEL SERVICE ROUTING)
 * =========================================================
 *
 * These are decoded inside nxt_syscall_dispatch().
 * They define which kernel service is executed.
 */
/**
 * @brief Service identifiers used as dispatch-table indices.
 * @warning Enumerator order must remain synchronized with syscall_table.
 */
typedef enum
{
    /* -------------------------
     * Debug / Test
     * ------------------------- */
    NXT_SYSCALL_TEST = 0, /**< Route to the default test handler. */


    /* -------------------------
     * Time / Scheduler
     * ------------------------- */
    NXT_SYSCALL_DELAY, /**< Delay the current task. */
    NXT_SYSCALL_YIELD, /**< Request scheduler yield behavior. */
    NXT_SYSCALL_GET_TICK, /**< Read the current kernel tick. */


    /* -------------------------
     * Task Management
     * ------------------------- */
    NXT_SYSCALL_TASK_CREATE, /**< Create a task from packed parameters. */
    NXT_SYSCALL_TASK_DESTROY, /**< Terminate a task. */
    NXT_SYSCALL_TASK_SUSPEND, /**< Suspend a task. */
    NXT_SYSCALL_TASK_RESUME, /**< Resume a task. */

    /* -------------------------
     * Mutex
     * ------------------------- */
    NXT_SYSCALL_MUTEX_CREATE, /**< Initialize a mutex. */
    NXT_SYSCALL_MUTEX_LOCK, /**< Acquire or wait for a mutex. */
    NXT_SYSCALL_MUTEX_UNLOCK, /**< Release a mutex. */

    /* -------------------------
     * SW Timer
     * ------------------------- */
    NXT_SYSCALL_TIMER_CREATE, /**< Initialize a software timer. */
    NXT_SYSCALL_TIMER_DESTROY, /**< Delete a software timer. */
    NXT_SYSCALL_TIMER_START, /**< Start a software timer. */
    NXT_SYSCALL_TIMER_RESTART, /**< Restart a software timer. */
    NXT_SYSCALL_TIMER_STOP, /**< Stop a software timer. */
    NXT_SYSCALL_TIMER_CHANGE_PERIOD, /**< Change a timer period. */
    NXT_SYSCALL_TIMER_GET_STATUS, /**< Read a timer state. */
    NXT_SYSCALL_TIMER_GET_REMAINING, /**< Read remaining timer ticks. */

    /* -------------------------
     * Event Flags
     * ------------------------- */
    NXT_SYSCALL_EVENT_FLAGS_CREATE, /**< Initialize event flags. */
    NXT_SYSCALL_EVENT_FLAGS_SET, /**< Set event bits. */
    NXT_SYSCALL_EVENT_FLAGS_CLEAR, /**< Clear event bits. */
    NXT_SYSCALL_EVENT_FLAGS_WAIT, /**< Wait for an event condition. */
    NXT_SYSCALL_EVENT_FLAGS_GET, /**< Read current event bits. */

    NXT_SYSCALL_EVENT_FLAGS_DESTROY, /**< Delete an event-flags object. */

    /* Existing IPC and memory services; appended to preserve earlier IDs. */
    NXT_SYSCALL_SEMAPHORE_CREATE,
    NXT_SYSCALL_SEMAPHORE_TAKE,
    NXT_SYSCALL_SEMAPHORE_GIVE,
    NXT_SYSCALL_SEMAPHORE_GET_COUNT,
    NXT_SYSCALL_SEMAPHORE_GET_MAX_COUNT,
    NXT_SYSCALL_SEMAPHORE_RESET,
    NXT_SYSCALL_SEMAPHORE_DESTROY,
    NXT_SYSCALL_SEMAPHORE_GET_WAITER_COUNT,

    NXT_SYSCALL_QUEUE_CREATE,
    NXT_SYSCALL_QUEUE_DESTROY,
    NXT_SYSCALL_QUEUE_SEND,
    NXT_SYSCALL_QUEUE_RECEIVE,
    NXT_SYSCALL_QUEUE_PEEK,
    NXT_SYSCALL_QUEUE_RESET,
    NXT_SYSCALL_QUEUE_GET_COUNT,
    NXT_SYSCALL_QUEUE_GET_FREE,
    NXT_SYSCALL_QUEUE_IS_EMPTY,
    NXT_SYSCALL_QUEUE_IS_FULL,
    NXT_SYSCALL_QUEUE_GET_STATS,
    NXT_SYSCALL_MAILBOX_CREATE,
    NXT_SYSCALL_MAILBOX_SEND,
    NXT_SYSCALL_MAILBOX_RECEIVE,
    NXT_SYSCALL_MAILBOX_PEEK,
    NXT_SYSCALL_MAILBOX_CLEAR,
    NXT_SYSCALL_MAILBOX_GET_STATE,
    NXT_SYSCALL_MAILBOX_GET_STATS,
    NXT_SYSCALL_STREAM_BUFFER_CREATE,
    NXT_SYSCALL_STREAM_BUFFER_RESET,
    NXT_SYSCALL_STREAM_BUFFER_SEND,
    NXT_SYSCALL_STREAM_BUFFER_RECEIVE,
    NXT_SYSCALL_STREAM_BUFFER_BYTES_AVAILABLE,
    NXT_SYSCALL_STREAM_BUFFER_SPACE_AVAILABLE,
    NXT_SYSCALL_STREAM_BUFFER_CAPACITY,
    NXT_SYSCALL_STREAM_BUFFER_IS_EMPTY,
    NXT_SYSCALL_STREAM_BUFFER_IS_FULL,
    NXT_SYSCALL_MEMPOOL_CREATE,
    NXT_SYSCALL_MEMPOOL_DESTROY,
    NXT_SYSCALL_MEMPOOL_ALLOC,
    NXT_SYSCALL_MEMPOOL_FREE,
    NXT_SYSCALL_MEMPOOL_RESET,
    NXT_SYSCALL_MEMPOOL_GET_STATS,
    NXT_SYSCALL_MEMPOOL_GET_BLOCK_SIZE,
    NXT_SYSCALL_MEMPOOL_GET_BLOCK_COUNT,
    NXT_SYSCALL_MEMPOOL_GET_FREE_BLOCKS,
    NXT_SYSCALL_MEMPOOL_GET_USED_BLOCKS,
    NXT_SYSCALL_MEMPOOL_IS_EMPTY,
    NXT_SYSCALL_MEMPOOL_IS_FULL,

    NXT_SYSCALL_CPU_STATS_GET, /**< Existing system CPU accounting snapshot. */

    NXT_SYSCALL_MAX, /**< Number of table slots; not a service identifier. */

} nxt_syscall_id_t;

/* =========================================================
 * SYSCALL PRIVILEGE LEVEL
 * =========================================================
 * Lower value = less privilege
 *
 * USER:    Normal application/task context.
 * KERNEL:  Kernel-only operation.
 * =========================================================
 */
/** @brief Numeric task privilege levels used by policy comparisons. */
typedef enum
{
    NXT_PRIV_USER   = 0, /**< Normal application-task privilege. */
    NXT_PRIV_KERNEL = 1 /**< Kernel-task privilege. */
} nxt_syscall_privilege_t;

/** @brief Completion state carried in the request ABI. */
typedef enum
{
    NXT_SYSCALL_STATE_DONE = 0, /**< Request is complete. */
    NXT_SYSCALL_STATE_BLOCKED /**< Request completion is deferred. */
} nxt_syscall_state_t;

/* =========================================================
 * SYSCALL REQUEST ABI STRUCTURE
 * =========================================================
 *
 * This structure is passed from USER ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ KERNEL via SVC.
 *
 * IMPORTANT:
 * - Must remain ABI stable (DO NOT change layout lightly)
 * - Used directly in SVC handler
 */
/**
 * @brief Request block exchanged between an unprivileged wrapper and SVC code.
 *
 * @warning Field order, widths, alignment, and total size form the syscall ABI.
 * Wrappers zero-initialize the complete request before assigning service arguments.
 */
typedef struct
{
    uint32_t id; /**< nxt_syscall_id_t selector. */
    nxt_syscall_state_t state; /**< Completion state; initialized to DONE. */
    union {
        struct {
            uint32_t a; /**< First encoded argument. */
            uint32_t b; /**< Second encoded argument. */
            uint32_t c; /**< Third encoded argument. */
            uint32_t d; /**< Fourth encoded argument. */
        } args;

        uint32_t raw[4]; /**< Raw view of all four argument words. */
    };

    uint32_t  ret; /**< Kernel result or deferred wakeup result. */
    uint32_t  value; /**< Optional scalar output populated by query handlers. */
    uint16_t  version; /**< NXT_SYSCALL_VERSION supplied by the wrapper. */
    uint16_t  size; /**< Wrapper's sizeof(nxt_syscall_req_t). */
    uint32_t  magic; /**< NXT_SYSCALL_MAGIC validation signature. */

} nxt_syscall_req_t;

/* =========================================================
 * TASK CREATE PARAM BLOCK
 * =========================================================
 *
 * Used to safely pass structured arguments via syscall.
 */
/** @brief Packed arguments passed to the privileged task-create handler. */
typedef struct
{
    void     *tcb; /**< Caller-owned task control block storage. */
    void    (*entry)(void *); /**< Task entry function. */
    void     *arg; /**< Argument forwarded to entry. */
    uint8_t  *name; /**< Task-name pointer forwarded without validation. */
    void     *stack; /**< Caller-owned stack storage. */
    uint32_t  stack_size_words; /**< Stack capacity in words. */
    uint32_t  priority; /**< Requested task priority. */
    uint32_t  privilege; /**< Privilege assigned to the new task. */
    uint32_t  permission; /**< Permission bitmap assigned to the new task. */
} nxt_task_create_params_t;


/* =========================================================
 * ABI VALIDATION MAGIC
 * ========================================================= */
/** @brief Request validation signature containing ASCII "NXTC". */
#define NXT_SYSCALL_MAGIC   (0x4E585443) /* "NXTC" */
/** @brief Current request-layout and service-contract ABI version. */
#define NXT_SYSCALL_VERSION 2

/* =========================================================
 * USER SPACE SYSCALL API
 * =========================================================
 *
 * These functions are called by applications.
 * They internally trigger SVC instructions.
 */

/* -------------------------
 * Test syscall
 * ------------------------- */
/**
 * @brief Invoke the test service.
 *
 * Used to validate syscall mechanism (SVC ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ dispatcher ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ kernel).
 *
 * @param[in] a First test value.
 * @param[in] b Second test value.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Implemented through the common initialized-request transport.
 */
nxt_syscall_status_t nxt_syscall_test(uint32_t a, uint32_t b);


/* -------------------------
 * Scheduler control
 * ------------------------- */
/**
 * @brief Invoke the kernel yield service.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Requests rotation within the current priority and PendSV selection.
 */
nxt_syscall_status_t nxt_syscall_yield(void);


/**
 * @brief Delay the current task by a relative tick count.
 *
 * The value is passed directly to the kernel without unit conversion.
 *
 * @param[in] ms Relative delay in kernel ticks; zero does not block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms);

/* -------------------------
 * Task management
 * ------------------------- */
/**
 * @brief Create a user task through the privileged kernel service.
 *
 * @param[out] tcb Caller-owned task control block storage.
 * @param[in] entry Task entry function.
 * @param[in] arg Argument forwarded to @p entry.
 * @param[in] name Task-name pointer forwarded without validation.
 * @param[in,out] stack Caller-owned stack storage.
 * @param[in] stack_size_words Stack capacity in words.
 * @param[in] priority Requested task priority.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note The wrapper assigns NXT_PRIV_USER and NXT_PERM_USER_TASK.
 */
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
    // uint32_t  privilege,
    // uint32_t  permission
);

/**
 * @brief Request deletion of a task.
 *
 * @param[in,out] tcb Task control block to delete.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @warning The idle task, blocked tasks, already-deleted tasks, and tasks
 *          holding mutexes cannot be deleted.
 */
nxt_syscall_status_t nxt_syscall_task_destroy(void *tcb);

/**
 * @brief Suspend a task through the privileged scheduler service.
 *
 * @param[in,out] tcb Initialized task control block to suspend.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb);

/**
 * @brief Resume a task through the privileged scheduler service.
 *
 * @param[in,out] tcb Initialized task control block to resume.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_task_resume(void *tcb);

/* -------------------------
 * Mutex Syscalls
 * ------------------------- */
/**
 * @brief Request mutex initialization.
 *
 * The mutex is initialized in the unlocked state and has no owner.
 *
 * @param[in,out] mutex Caller-owned mutex control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Creation validates writable storage and rejects an existing live object.
 */
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex);

/**
 * @brief Acquire a mutex.
 *
 * Attempts to acquire ownership of the specified mutex.
 *
 * @param[in,out] mutex Initialized mutex control block.
 * @param[in] timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or relative timeout ticks.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note A blocking call associates the stack-resident request with the current
 * task for deferred completion.
 */
nxt_syscall_status_t nxt_syscall_mutex_lock(void *mutex, uint32_t timeout);

/**
 * @brief Release a mutex.
 *
 * Releases ownership of the specified mutex.
 *
 * @param[in,out] mutex Initialized mutex owned by the caller.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Final release may transfer ownership to a waiter and reschedule.
 */
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex);

/**
 * @brief Marshal typed timer-creation arguments into a caller-stack parameter block.
 *
 * @param[in,out] timer Caller-owned timer storage.
 * @param[in] mode One-shot or periodic mode.
 * @param[in] period_tick Timer period in kernel ticks.
 * @param[in] callback Timer expiry callback.
 * @param[in] argument Opaque callback argument.
 *
 * @return Kernel completion or validation status.
 */
nxt_syscall_status_t nxt_syscall_timer_create(
    nxt_timer_t *timer,
    nxt_timer_mode_t mode,
    uint32_t period_tick,
    nxt_timer_callback_t callback,
    void *argument
);

/**
 * @brief Delete a software timer.
 *
 * Stops the timer and invalidates the timer object.
 *
 * @param[in,out] timer Initialized timer control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_destroy(nxt_timer_t  *timer);

/**
 * @brief Start a software timer.
 *
 * @param[in,out] timer Initialized timer control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_start(nxt_timer_t  *timer);

/**
 * @brief Stop a running timer.
 *
 * @param[in,out] timer Initialized timer control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_stop(nxt_timer_t  *timer);

/**
 * @brief Restart timer.
 *
 * Stops and starts timer again.
 *
 * @param[in,out] timer Initialized timer control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_restart(nxt_timer_t  *timer);

/**
 * @brief Change timer period.
 *
 * If timer is running, it is restarted using
 * the new period.
 *
 * @param[in,out] timer Initialized timer control block.
 * @param[in] period_tick New period in kernel ticks.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_change_period(nxt_timer_t  *timer, uint32_t period_tick);

/**
 * @brief Get timer state.
 *
 * @param[in] timer Initialized timer control block.
 * @param[out] state Destination for the state returned in req.value.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note NULL outputs are rejected; errors preserve the previous output value.
 */
nxt_syscall_status_t nxt_syscall_timer_get_state(
    nxt_timer_t  *timer,
    nxt_timer_state_t *state);

/**
 * @brief Get remaining ticks.
 *
 * @param[in] timer Initialized timer control block.
 * @param[out] remaining Destination for the remaining tick count.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note NULL outputs are rejected; errors preserve the previous output value.
 */
nxt_syscall_status_t nxt_syscall_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining );

/**
 * @brief Create event flags object.
 * Initializes an event flags control block.
 *
 * @param[in,out] event Caller-owned event-flags control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Creation validates writable storage and rejects an existing live object.
 */
nxt_syscall_status_t nxt_syscall_event_flags_create(
    nxt_event_flags_t *event);


/**
 * @brief Set event flags.
 *
 * Sets one or more event bits. Tasks waiting on
 * matching conditions may be released.
 *
 * @param[in,out] event Initialized event-flags control block.
 * @param[in] flags Bits to set.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note Satisfied waiters may be made ready and cause scheduler evaluation.
 */
nxt_syscall_status_t nxt_syscall_event_flags_set(
    nxt_event_flags_t *event,
    uint32_t flags);

/**
 * @brief Clear event flags.
 *
 * Clears one or more event bits.
 *
 * @param[in,out] event Initialized event-flags control block.
 * @param[in] flags Bits to clear.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_event_flags_clear(
    nxt_event_flags_t *event,
    uint32_t flags);


/**
 * @brief Wait for event flags.
 *
 * Blocks the calling task until the requested
 * event condition is satisfied or timeout occurs.
 *
 * @param[in,out] event Initialized event-flags control block.
 * @param[in] flags Requested event bits.
 * @param[in] option Wait options.
 *               WAIT_ANY / WAIT_ALL /
 *               AUTO_CLEAR
 * @param[in] timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or relative timeout ticks.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note The calling task may be blocked and the request completed on wakeup.
 */
nxt_syscall_status_t nxt_syscall_event_flags_wait(
    nxt_event_flags_t *event,
    uint32_t flags,
    uint32_t option,
    uint32_t timeout);


/**
 * @brief Get current event flags.
 *
 * Reads current event bit state.
 *
 * @param[in] event Initialized event-flags control block.
 * @param[out] flags Non-NULL destination for current event bits.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 *
 * @note NULL outputs are rejected; errors preserve the previous output value.
 */
nxt_syscall_status_t nxt_syscall_event_flags_get(
    nxt_event_flags_t *event,
    uint32_t *flags);

/* =========================================================
 * KERNEL BOOTSTRAP (SPECIAL SVC ENTRY ONLY)
 * =========================================================
 *
 * This is NOT a normal syscall.
 * It is used only once during system startup:
 *
 *   - switches CPU into thread mode
 *   - loads first task
 *   - starts scheduler
 *
 * @warning Intended not to return. Repeated bootstrap, missing current task,
 * or an unknown SVC enters a permanent loop in the handler.
 */
/**
 * @brief Start the scheduler and first task through the bootstrap SVC.
 *
 * @return Does not return after a successful scheduler start.
 *
 * @note Used once during system startup; bypasses the normal request ABI.
 */
void nxt_syscall_start_bootstrap(void);

/**
 * @brief Handle an unsupported SVC operation.
 *
 * @details
 * Records an invalid SVC panic and permanently halts kernel execution.
 *
 * @return Does not return; kernel execution halts after recording the panic.
 */
NXT_NORETURN
void nxt_syscall_invalid_svc(void);


/*==============================================================================
 *                          SEMAPHORE SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Initializes semaphore metadata, counter state, and waiter list.
 *
 * @param[out] sem           Caller-owned semaphore object.
 * @param[in]  initial_count Initial number of available tokens.
 * @param[in]  max_count     Nonzero maximum number of tokens.
 * @param[in]  privilege     Privilege metadata stored in the object header.
 * @param[in]  permission    Permission mask stored in the object header.
 * @param[in]  flags         Object flags stored in the object header.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_semaphore_create(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
);

/**
 * @brief Take one semaphore token.
 *
 * @param[in,out] sem     Semaphore to take.
 * @param[in]     timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or a tick count.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Supported in peripheral ISR context. Bootstrap and ISR callers must use NXT_NO_WAIT.
 */
nxt_syscall_status_t nxt_syscall_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout
);

/**
 * @brief Give one semaphore token.
 *
 * @param[in,out] sem Semaphore to give.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_semaphore_give(
    nxt_semaphore_t *sem
);

/**
 * @brief Get current semaphore count.
 *
 * @param[in]  sem   Semaphore to query.
 * @param[out] count Destination for the current token count.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
);

/**
 * @brief Get semaphore maximum count.
 *
 * @param[in]  sem       Semaphore to query.
 * @param[out] max_count Destination for the configured maximum count.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count
);

/**
 * @brief Reset semaphore count to zero.
 *
 * @param[in,out] sem Semaphore to reset.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_semaphore_reset(
    nxt_semaphore_t *sem
);

/**
 * @brief Destroys an unused semaphore object.
 *
 * @param[in,out] sem Semaphore to destroy.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_semaphore_destroy(
    nxt_semaphore_t *sem
);

/**
 * @brief Read the number of tasks waiting on a semaphore.
 *
 * @param[in] sem Registered component control block.
 * @param[out] count Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_semaphore_get_waiter_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
);


/*==============================================================================
 *                            QUEUE SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Initializes and registers a statically backed queue.
 *
 * @param[out] queue      Queue control block to initialize.
 * @param[in,out]  buffer     Storage for at least @p item_size multiplied by
 * @param[in]  item_size  Nonzero size of each item in bytes.
 * @param[in]  item_count Nonzero number of item slots.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count
);

/**
 * @brief Unregisters and invalidates a queue object.
 *
 * @param[in,out] queue Queue to destroy.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_queue_destroy(
    nxt_queue_t *queue
);

/**
 * @brief Copies one fixed-size item to the FIFO tail.
 *
 * @param[in,out] queue   Destination queue.
 * @param[in]     item    Readable source of queue->item_size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout
);

/**
 * @brief Removes the FIFO head and copies it to caller storage.
 *
 * @param[in,out] queue   Source queue.
 * @param[out]    item    Writable destination of queue->item_size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout
);

/**
 * @brief Copies the FIFO head without removing it.
 *
 * @param[in]  queue Source queue.
 * @param[out] item  Writable destination of queue->item_size bytes.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_peek(
    const nxt_queue_t *queue,
    void *item
);

/**
 * @brief Makes the queue empty by resetting its ring indices.
 *
 * @param[in,out] queue Queue to reset.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_queue_reset(
    nxt_queue_t *queue
);

/**
 * @brief Read the number of queued items.
 *
 * @param[in] queue Registered component control block.
 * @param[out] count Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_get_count(
    const nxt_queue_t *queue,
    uint32_t *count
);

/**
 * @brief Read the number of free queue slots.
 *
 * @param[in] queue Registered component control block.
 * @param[out] free_slots Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_get_free(
    const nxt_queue_t *queue,
    uint32_t *free_slots
);

/**
 * @brief Check whether a queue is empty.
 *
 * @param[in] queue Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_is_empty(
    const nxt_queue_t *queue,
    bool *result
);

/**
 * @brief Check whether a queue is full.
 *
 * @param[in] queue Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_is_full(
    const nxt_queue_t *queue,
    bool *result
);

/**
 * @brief Copy a consistent queue statistics snapshot.
 *
 * @param[in] queue Registered component control block.
 * @param[out] stats Destination copied statistics snapshot, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_queue_get_stats(
    const nxt_queue_t *queue,
    nxt_queue_stats_t *stats
);


/*==============================================================================
 *                           MAILBOX SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Initializes and registers a single-slot mailbox.
 *
 * @param[out] mailbox Caller-owned mailbox object to initialize.
 * @param[in,out] buffer Caller-owned message storage retained by the mailbox.
 * @param[in] size Fixed number of bytes copied by send, receive, and peek.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mailbox_create(
    nxt_mailbox_t *mailbox,
    void *buffer,
    uint32_t size
);

/**
 * @brief Copies a message into the mailbox, overwriting any unread message.
 *
 * @param[in,out] mailbox Initialized mailbox object.
 * @param[in] message Source buffer containing at least mailbox->size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mailbox_send(
    nxt_mailbox_t *mailbox,
    const void *message,
    uint32_t timeout
);

/**
 * @brief Copies and consumes the current mailbox message.
 *
 * @param[in,out] mailbox Initialized mailbox object.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mailbox_receive(
    nxt_mailbox_t *mailbox,
    void *message,
    uint32_t timeout
);

/**
 * @brief Copies the current message without consuming it.
 *
 * @param[in] mailbox Mailbox to inspect.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mailbox_peek(
    nxt_mailbox_t *mailbox,
    void *message
);

/**
 * @brief Marks a mailbox empty and zeroes its backing storage.
 *
 * @param[in,out] mailbox Mailbox to clear.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mailbox_clear(
    nxt_mailbox_t *mailbox
);

/**
 * @brief Read the mailbox state.
 *
 * @param[in] mailbox Registered component control block.
 * @param[out] state Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mailbox_get_state(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_state_t *state
);

/**
 * @brief Copy a consistent mailbox statistics snapshot.
 *
 * @param[in] mailbox Registered component control block.
 * @param[out] stats Destination copied statistics snapshot, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mailbox_get_stats(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_stats_t *stats
);


/*==============================================================================
 *                        STREAM BUFFER SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Initialize a stream buffer.
 *
 * @param[out] stream       Stream-buffer object to initialize.
 * @param[in,out]  storage      Caller-provided writable byte storage.
 * @param[in]  storage_size Nonzero storage capacity in bytes.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_create(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
);

/**
 * @brief Reset a stream buffer.
 *
 * @param[in,out] stream Stream buffer to reset.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_reset(
    nxt_stream_buffer_t *stream
);

/**
 * @brief Send bytes to a stream buffer.
 *
 * @param[in,out] stream Registered component control block.
 * @param[in] data Transfer buffer valid for size bytes.
 * @param[in] size Maximum number of bytes to transfer.
 * @param[in] timeout NXT_NO_WAIT; blocking transfer is unsupported.
 * @param[out] transferred Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
);

/**
 * @brief Receive bytes from a stream buffer.
 *
 * @param[in,out] stream Registered component control block.
 * @param[out] data Transfer buffer valid for size bytes.
 * @param[in] size Maximum number of bytes to transfer.
 * @param[in] timeout NXT_NO_WAIT; blocking transfer is unsupported.
 * @param[out] transferred Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
);

/**
 * @brief Read the number of available stream bytes.
 *
 * @param[in] stream Registered component control block.
 * @param[out] bytes Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream,
    size_t *bytes
);

/**
 * @brief Read the number of free stream bytes.
 *
 * @param[in] stream Registered component control block.
 * @param[out] space Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream,
    size_t *space
);

/**
 * @brief Read the stream-buffer capacity.
 *
 * @param[in] stream Registered component control block.
 * @param[out] capacity Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream,
    size_t *capacity
);

/**
 * @brief Check whether a stream buffer is empty.
 *
 * @param[in] stream Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream,
    bool *result
);

/**
 * @brief Check whether a stream buffer is full.
 *
 * @param[in] stream Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream,
    bool *result
);


/*==============================================================================
 *                           MEMPOOL SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Create a memory pool.
 *
 * @param[out] pool Pool object to initialize and register.
 * @param[in,out] memory Caller-owned backing region overwritten with free-list
 * links while blocks are free.
 * @param[in] block_count Nonzero number of blocks.
 * @param[in] block_size Nonzero requested bytes per block; rounded upward to
 * NXT_MEMPOOL_ALIGNMENT.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size
);

/**
 * @brief Destroy a memory pool.
 *
 * @param[in,out] pool Pool object to destroy.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mempool_destroy(
    nxt_mempool_t *pool
);

/**
 * @brief Allocate one block.
 *
 * @param[in,out] pool Pool from which to allocate.
 * @param[out] block Destination for the allocated block pointer.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout
);

/**
 * @brief Return a block to the pool.
 *
 * @param[in,out] pool Pool to receive the block.
 * @param[in,out] block Exact block-start address returned by this pool.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mempool_free(
    nxt_mempool_t *pool,
    void *block
);

/**
 * @brief Reset a memory pool.
 *
 * @param[in,out] pool Pool to reset.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_mempool_reset(
    nxt_mempool_t *pool
);

/**
 * @brief Get runtime statistics.
 *
 * @param[in] pool Pool to query.
 * @param[out] stats Destination for a statistics snapshot.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats
);

/**
 * @brief Read the aligned memory-pool block size.
 *
 * @param[in] pool Registered component control block.
 * @param[out] block_size Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_get_block_size(
    const nxt_mempool_t *pool,
    uint32_t *block_size
);

/**
 * @brief Read the memory-pool block count.
 *
 * @param[in] pool Registered component control block.
 * @param[out] block_count Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_get_block_count(
    const nxt_mempool_t *pool,
    uint32_t *block_count
);

/**
 * @brief Read the number of free memory-pool blocks.
 *
 * @param[in] pool Registered component control block.
 * @param[out] free_blocks Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_get_free_blocks(
    const nxt_mempool_t *pool,
    uint32_t *free_blocks
);

/**
 * @brief Read the number of allocated memory-pool blocks.
 *
 * @param[in] pool Registered component control block.
 * @param[out] used_blocks Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_get_used_blocks(
    const nxt_mempool_t *pool,
    uint32_t *used_blocks
);

/**
 * @brief Check whether no memory-pool blocks are allocated.
 *
 * @param[in] pool Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_is_empty(
    const nxt_mempool_t *pool,
    bool *result
);

/**
 * @brief Check whether every memory-pool block is allocated.
 *
 * @param[in] pool Registered component control block.
 * @param[out] result Destination value, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_mempool_is_full(
    const nxt_mempool_t *pool,
    bool *result
);


/*==============================================================================
 *                          CPU STATS SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Copy a consistent system CPU accounting snapshot.
 *
 * @param[out] stats Destination snapshot, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 */
nxt_syscall_status_t nxt_syscall_get_cpu_stats(
    nxt_system_cpu_stats_t *stats
);


/**
 * @brief Initialize the existing binary semaphore specialization.
 *
 * @param[out] sem Caller-owned semaphore control block to initialize.
 * @param[in] initial_state True for one available token; false for zero tokens.
 * @param[in] privilege Privilege metadata stored in the object header.
 * @param[in] permission Permission mask stored in the object header.
 * @param[in] flags Object flags stored in the object header.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_binary_semaphore_create(
    nxt_semaphore_t *sem,
    bool initial_state,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
);



/**
 * @brief Read the current wrapping kernel tick count.
 *
 * @param[out] tick Destination tick count, written only on success.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 *
 * @note Output values are written only when the service succeeds.
 *
 * @note Callable from a supported peripheral ISR after kernel startup.
 */
nxt_syscall_status_t nxt_syscall_get_tick(uint32_t *tick);

/**
 * @brief Delete an event-flags object and cancel its pending waits.
 *
 * @param[in,out] event Registered event-flags object to delete.
 *
 * @return NXT_KERNEL_OK on success, or a kernel validation or service error.
 */
nxt_syscall_status_t nxt_syscall_event_flags_destroy(nxt_event_flags_t *event);

#ifdef __cplusplus
}
#endif

#endif /* NXT_SYSCALL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
