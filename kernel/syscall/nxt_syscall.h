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
 * Wrapper return values are raw nxt_kernel_status_t numbers cast to
 * nxt_syscall_status_t; the two enumerations are not fully mapped.
 * nxt_syscall_test() is declared but has no implementation; task deletion is
 * implemented by nxt_syscall_task_delete().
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
#include "nxt_api_section.h"

/* =========================================================
 * NXT SYSCALL ABSTRACTION LAYER
 * =========================================================
 *
 * This file defines the SYSTEM CALL INTERFACE between:
 *
 *   USER SPACE  →  KERNEL SPACE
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
/** @brief Mark the service user-callable; currently not enforced. */
#define NXT_SYSCALL_FLAG_USER_CALLABLE    (1U << 1)
/** @brief Mark a service kernel-only; currently not enforced. */
#define NXT_SYSCALL_FLAG_KERNEL_ONLY      (1U << 2)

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
#define NXT_PERM_TASK_DELETE           (1U << 2)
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
#define NXT_PERM_TIMER_DELETE          (1U << 11)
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
#define NXT_PERM_EVENT_FLAGS_DELETE    (1U << 22)


/** @brief Union of every permission bit defined by this component. */
#define NXT_PERM_ALL                    \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_CREATE           |   \
     NXT_PERM_TASK_DELETE           |   \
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
     NXT_PERM_TIMER_DELETE          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT      |   \
     NXT_PERM_EVENT_FLAGS_DELETE)

/**
 * @brief Default permission bitmap assigned by the task-create wrapper.
 * @note Task creation and reserved control/system permissions are absent.
 */
#define NXT_PERM_USER_TASK              \
    (NXT_PERM_TASK_DELAY            |   \
     NXT_PERM_TASK_DELETE           |   \
     NXT_PERM_TASK_SUSPEND          |   \
     NXT_PERM_TASK_RESUME           |   \
     NXT_PERM_MUTEX_CREATE          |   \
     NXT_PERM_MUTEX_LOCK            |   \
     NXT_PERM_MUTEX_UNLOCK          |   \
     NXT_PERM_TIMER_START           |   \
     NXT_PERM_TIMER_RESTART         |   \
     NXT_PERM_TIMER_STOP            |   \
     NXT_PERM_TIMER_DELETE          |   \
     NXT_PERM_TIMER_CHANGE_PERIOD   |   \
     NXT_PERM_TIMER_QUERY           |   \
     NXT_PERM_EVENT_FLAGS_CREATE    |   \
     NXT_PERM_EVENT_FLAGS_SET       |   \
     NXT_PERM_EVENT_FLAGS_CLEAR     |   \
     NXT_PERM_EVENT_FLAGS_QUERY     |   \
     NXT_PERM_EVENT_FLAGS_WAIT      |   \
     NXT_PERM_EVENT_FLAGS_DELETE)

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
    NXT_SYSCALL_TASK_DELETE, /**< Terminate a task. */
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
    NXT_SYSCALL_TIMER_DELETE, /**< Delete a software timer. */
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

    NXT_SYSCALL_EVENT_FLAGS_DELETE, /**< Delete an event-flags object. */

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
 * This structure is passed from USER → KERNEL via SVC.
 *
 * IMPORTANT:
 * - Must remain ABI stable (DO NOT change layout lightly)
 * - Used directly in SVC handler
 */
/**
 * @brief Request block exchanged between an unprivileged wrapper and SVC code.
 *
 * @warning Field order, widths, alignment, and total size form the syscall ABI.
 * The wrapper initializer does not initialize state, value, or unused argument
 * slots; handlers must read only fields defined for the selected service.
 */
typedef struct
{
    uint32_t id; /**< nxt_syscall_id_t selector. */
    nxt_syscall_state_t state; /**< Completion state; currently not initialized by wrappers. */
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
/** @brief Current request-layout ABI version. */
#define NXT_SYSCALL_VERSION 1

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
 * Used to validate syscall mechanism (SVC → dispatcher → kernel).
 *
 * @param[in] a First test value.
 * @param[in] b Second test value.
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @warning This function is declared but has no definition in the component.
 */
nxt_syscall_status_t nxt_syscall_test(uint32_t a, uint32_t b);


/* -------------------------
 * Scheduler control
 * ------------------------- */
/**
 * @brief Invoke the kernel yield service.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @note The kernel currently returns its blocking sentinel while the scheduler
 * call and explicit reschedule request remain commented out.
 */
nxt_syscall_status_t nxt_syscall_yield(void);


/**
 * @brief Delay the current task by a relative tick count.
 *
 * The value is passed directly to the kernel without unit conversion.
 *
 * @param[in] ms Relative delay in kernel ticks; zero does not block.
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
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @warning The idle task, blocked tasks, already-deleted tasks, and tasks
 *          holding mutexes cannot be deleted.
 */
nxt_syscall_status_t nxt_syscall_task_delete(void *tcb);

/**
 * @brief Suspend a task through the privileged scheduler service.
 *
 * @param[in,out] tcb Initialized task control block to suspend.
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb);

/**
 * @brief Resume a task through the privileged scheduler service.
 *
 * @param[in,out] tcb Initialized task control block to resume.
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
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @warning Pre-dispatch validation currently requires valid mutex metadata even
 * though the selected kernel service initializes the object.
 */
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex);

/**
 * @brief Acquire a mutex.
 *
 * Attempts to acquire ownership of the specified mutex.
 *
 * @param[in,out] mutex Initialized mutex control block.
 * @param[in] timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or relative timeout ticks.
 * @return Raw kernel result cast to nxt_syscall_status_t.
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
 * @note Final release may transfer ownership to a waiter and reschedule.
 */
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex);

/**
 * @brief Create a software timer.
 *
 * Initializes a timer object but does not start it.
 *
 * @param[in] params Timer, mode, period, callback, and callback argument.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @warning Validation checks only that @p params is non-NULL and four-byte
 * aligned before the kernel dereferences its fields.
 */
nxt_syscall_status_t nxt_syscall_timer_create(
    nxt_timer_create_params_t *params );

/**
 * @brief Delete a software timer.
 *
 * Stops the timer and invalidates the timer object.
 *
 * @param[in,out] timer Initialized timer control block.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 */
nxt_syscall_status_t nxt_syscall_timer_delete(nxt_timer_t  *timer);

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
 * @warning @p state is dereferenced unconditionally, even when it is NULL or
 * the syscall reports an error.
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
 * @warning @p remaining is dereferenced unconditionally, even when it is NULL
 * or the syscall reports an error.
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
 * @warning Pre-dispatch validation currently requires valid event-flags object
 * metadata even though the selected service initializes the object.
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
 * @param[out] flags Optional destination for current event bits.
 *
 * @return Raw kernel result cast to nxt_syscall_status_t.
 * @note A non-NULL @p flags destination is updated from req.value regardless of
 * the returned status.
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
void nxt_syscall_start_bootstrap(void);

/**
 * @brief Handle an unsupported SVC operation.
 *
 * @details
 * Records an invalid SVC panic and permanently halts kernel execution.
 *
 * @warning This function never returns.
 */
NXT_NORETURN
void nxt_syscall_invalid_svc(void);

#ifdef __cplusplus
}
#endif

/** @brief Read the kernel tick through SVC. */
nxt_syscall_status_t nxt_syscall_get_tick(uint32_t *tick);

/** @brief Delete an event group through SVC. */
nxt_syscall_status_t nxt_syscall_event_flags_delete(nxt_event_flags_t *event);

#endif /* NXT_SYSCALL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
