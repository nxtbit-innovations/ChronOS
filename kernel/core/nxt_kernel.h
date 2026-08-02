#ifndef NXT_KERNEL_H
#define NXT_KERNEL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "nxt_tcb.h"
#include "nxt_kernel_status.h"
#include "nxt_syscall.h"
/* =========================================================
 * NXT CORE KERNEL INTERFACE
 * =========================================================
 *
 * This header defines the INTERNAL KERNEL API for NxtCore RTOS.
 *
 * IMPORTANT DESIGN RULES:
 * ---------------------------------------------------------
 * 1. This API is NOT user-facing.
 * 2. It is called only from:
 *      - syscall dispatcher
 *      - kernel core
 *      - scheduler
 * 3. It must NOT be called directly from application code.
 *
 * =========================================================
 *
 * LAYER MODEL:
 *
 *   User API (nxt_api)
 *        ↓
 *   Syscall Layer (nxt_syscall)
 *        ↓
 *   Kernel Dispatcher
 *        ↓
 *   THIS KERNEL INTERFACE
 *        ↓
 *   Subsystems (task, scheduler, memory, etc.)
 *
 * =========================================================
 */

/* ============================================================================
 * KERNEL STATE
 * ============================================================================ */
typedef enum
{
    NXT_KERNEL_INITIALIZED = 0,
    NXT_KERNEL_STARTED,
    NXT_KERNEL_RUNNING,
    NXT_KERNEL_STOPPED,
} nxt_kernel_state_t;

/* =========================================================
 * KERNEL LIFECYCLE
 * ========================================================= */

/**
 * @brief Initialize kernel subsystems
 *
 * Initializes:
 * - task lists
 * - scheduler state
 * - system control flags
 */
void nxt_kernel_init(void);

/**
 * @brief Start kernel scheduler and first task
 *
 * This function:
 * - selects first task
 * - sets up CPU context
 * - enters thread mode
 *
 * WARNING:
 * This function does NOT return.
 */
void nxt_kernel_start(void);

/* =========================================================
 * TASK MANAGEMENT (KERNEL LEVEL)
 * =========================================================
 *
 * These functions are called ONLY by syscall dispatcher.
 * They operate on kernel internal data structures.
 */

/**
 * @brief Handle task creation syscall
 *
 * Extracts parameters from syscall request and creates task.
 *
 * @param req Syscall request structure
 * @return Kernel execution status
 */
nxt_kernel_status_t nxt_kernel_task_create(nxt_syscall_req_t *req);

/**
 * @brief Delete a suspended task
 *
 * Removes task from scheduler and frees resources.
 */
nxt_kernel_status_t nxt_kernel_task_delete(nxt_syscall_req_t *req);

/**
 * @brief Suspend a task (manual stop)
 *
 * Task is removed from scheduling until resumed.
 */
nxt_kernel_status_t nxt_kernel_task_suspend(nxt_syscall_req_t *req);

/**
 * @brief Resume a suspended task
 *
 * Moves task back to READY state.
 */
nxt_kernel_status_t nxt_kernel_task_resume(nxt_syscall_req_t *req);

/**
 * @brief Yield current task execution
 *
 * Forces scheduler to switch to next ready task.
 */
nxt_kernel_status_t nxt_kernel_task_yield(nxt_syscall_req_t *req);

/**
 * @brief Block current task for given ticks
 *
 * Moves task from RUNNING → BLOCKED state.
 * Scheduler will re-activate after timeout.
 */
nxt_kernel_status_t nxt_kernel_task_delay(nxt_syscall_req_t *req);

/* =========================================================
 * Mutex
 * ========================================================= */
/**
 * @brief Create and initialize a mutex object.
 *
 * Initializes the supplied mutex object 
 * and prepares it for use.
 */
nxt_kernel_status_t nxt_kernel_mutex_create(nxt_syscall_req_t *req);

/**
 * @brief Acquire ownership of a mutex.
 *
 * If the mutex is unlocked, ownership 
 * is assigned to the calling task.
 */
nxt_kernel_status_t nxt_kernel_mutex_lock(nxt_syscall_req_t *req);

/**
 * @brief Release a mutex.
 *
 * Releases ownership of the specified mutex. 
 * If other tasks are waiting,
 */
nxt_kernel_status_t nxt_kernel_mutex_unlock(nxt_syscall_req_t *req);

/* =========================================================
 * Software Timer
 * ========================================================= */
/**
 * @brief Create a software timer.
 *
 * Creates and initializes a software timer object.
 * The timer remains in the stopped state until started.
 */
nxt_kernel_status_t nxt_kernel_timer_create(nxt_syscall_req_t *req);

/**
 * @brief Delete a software timer.
 *
 * Stops the timer if it is currently running and
 * releases all kernel resources associated with it.
 */
nxt_kernel_status_t nxt_kernel_timer_delete(nxt_syscall_req_t *req);

/**
 * @brief Start a software timer.
 *
 * Starts a previously created timer. The timer begins
 * counting from its configured period.
 */
nxt_kernel_status_t nxt_kernel_timer_start(nxt_syscall_req_t *req);

/**
 * @brief Restart a software timer.
 *
 * Stops the timer if it is active and restarts it
 * using its configured period.
 */
nxt_kernel_status_t nxt_kernel_timer_restart(nxt_syscall_req_t *req);

/**
 * @brief Stop a software timer.
 *
 * Stops a running timer without deleting the timer object.
 * The timer may be started again later.
 */
nxt_kernel_status_t nxt_kernel_timer_stop(nxt_syscall_req_t *req);

/**
 * @brief Change the timer period.
 *
 * Updates the timer expiration period. If the timer is
 * currently running, the new period takes effect according
 * to the implementation policy.
 */
nxt_kernel_status_t nxt_kernel_timer_change_period(nxt_syscall_req_t *req);

/**
 * @brief Retrieve the current timer state.
 *
 * Returns the current state of the specified timer,
 * such as running or stopped.
 */
nxt_kernel_status_t nxt_kernel_timer_get_status(nxt_syscall_req_t *req);

/**
 * @brief Retrieve the remaining timer duration.
 *
 * Returns the number of ticks remaining until the timer
 * expires. If the timer is stopped, zero is returned.
 */
nxt_kernel_status_t nxt_kernel_timer_get_remaining(nxt_syscall_req_t *req);


/* =========================================================
 * EVENT FLAGS
 * ========================================================= */

/**
 * @brief Create an event flags object.
 *
 * Creates and initializes an event flags object.
 * All event bits are initially cleared.
 */
nxt_kernel_status_t nxt_kernel_event_flags_create(nxt_syscall_req_t *req);

/**
 * @brief Delete an event flags object.
 *
 * Deletes the specified event flags object.
 * Any tasks waiting on the object are released according
 * to the kernel deletion policy.
 */
nxt_kernel_status_t nxt_kernel_event_flags_delete(nxt_syscall_req_t *req);

/**
 * @brief Set one or more event flags.
 *
 * Sets the specified event bits. Any tasks waiting on
 * the event flags object are evaluated and awakened if
 * their wait conditions are satisfied.
 */
nxt_kernel_status_t nxt_kernel_event_flags_set(nxt_syscall_req_t *req);

/**
 * @brief Clear one or more event flags.
 *
 * Clears the specified event bits without affecting
 * any other bits in the event flags object.
 */
nxt_kernel_status_t nxt_kernel_event_flags_clear(nxt_syscall_req_t *req);

/**
 * @brief Wait for event flags.
 *
 * Blocks the calling task until the requested event
 * condition is satisfied or the specified timeout expires.
 *
 * The wait condition may be configured as WAIT_ANY or
 * WAIT_ALL depending on the supplied options.
 */
nxt_kernel_status_t nxt_kernel_event_flags_wait(nxt_syscall_req_t *req);

/**
 * @brief Retrieve the current event flags value.
 *
 * Returns the current event bit mask without modifying
 * the event flags object.
 */
nxt_kernel_status_t nxt_kernel_event_flags_get(nxt_syscall_req_t *req);

/**
 * @brief Retrieve the current event flags state.
 *
 * Returns implementation-specific information about
 * the event flags object, such as current flags and
 * object status.
 */
nxt_kernel_status_t nxt_kernel_event_flags_get_status(nxt_syscall_req_t *req);

/* =========================================================
 * DEFAULT CALL
 * ========================================================= */
/**
 * @brief Kernel default function
 *
 * @return kernel not implemented
 */
nxt_kernel_status_t nxt_kernel_default(nxt_syscall_req_t *req);


/* =========================================================
 * SYSTEM TICK
 * ========================================================= */

/**
 * @brief SysTick handler hook
 *
 * Called from interrupt handler.
 * Used for:
 * - time slicing
 * - delay counters
 * - scheduler tick updates
 */
void nxt_kernel_tick(void);

/* Critical section */
// uint32_t nxt_kernel_enter_critical(void);
// void     nxt_kernel_exit_critical(uint32_t state);

/* =========================================================
 * CRITICAL SECTION CONTROL
 * =========================================================
 *
 * Used to protect shared kernel structures from:
 * - SysTick interrupt
 * - SVC handler
 * - concurrent task execution (future SMP)
 *
 * On Cortex-M:
 * - disables/enables interrupts (BASEPRI or PRIMASK)
 */

/**
 * @brief Enter critical section
 *
 * Disables interrupts (or raises priority mask).
 *
 * @return previous interrupt state (restore value)
 */
uint32_t nxt_kernel_enter_critical(void);

/**
 * @brief Exit critical section
 *
 * Restores previous interrupt state.
 *
 * @param state value returned from enter_critical()
 */
void nxt_kernel_exit_critical(uint32_t state);

/* =========================================================
 * KERNEL STATE CONTROL
 * ========================================================= */

/**
 * @brief Set kernel running flag
 */
void nxt_kernel_set_running(void);

/**
 * @brief Get kernel state
 *
 * @return Current kernel state
 */

nxt_kernel_state_t nxt_kernel_get_state(void);

/**
 * @brief Get kernal tick
 *
 * @return current kernel tick
 */
uint32_t nxt_kernel_get_tick(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_KERNEL_H */