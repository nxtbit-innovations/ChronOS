#ifndef NXT_API_H
#define NXT_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "nxt_syscall.h"

/* =========================================================
 * NXT RTOS USER API LAYER
 * =========================================================
 *
 * This file defines the USER SPACE API for NxtCore RTOS.
 *
 * - All functions in this file are USER-FACING APIs.
 * - These APIs DO NOT execute kernel logic directly.
 * - Instead, they package arguments into a syscall request
 *   and trigger an SVC (Supervisor Call).
 *
 * Execution flow:
 *
 *   User Application
 *        ↓
 *   nxt_api.h / nxt_api.c (THIS LAYER)
 *        ↓
 *   SVC instruction
 *        ↓
 *   SVC Handler (kernel entry)
 *        ↓
 *   nxt_syscall_dispatch()
 *        ↓
 *   Kernel subsystem (task/scheduler/etc.)
 *
 * =========================================================
 */


/* =========================================================
 * Common Syscall Status Type
 * =========================================================
 *
 * Returned to user after syscall completion.
 * Represents success / error / kernel-defined states.
 */
typedef nxt_syscall_status_t nxt_api_status_t;


/* =========================================================
 * NXT RTOS PUBLIC API LAYER
 * ---------------------------------------------------------
 * This file exposes ONLY user-level OS control APIs.
 * Kernel internal functions (SVC handler, scheduler internals)
 * must NOT be exposed here.
 * ========================================================= */

/* =========================
 * Kernel / OS Lifecycle API
 * ========================= */
/**
 * @brief Initialize the NXT kernel.
 *
 * This function prepares all kernel subsystems:
 * - scheduler structures
 * - task lists
 * - system tick (if enabled)
 *
 * Must be called before creating tasks.
 */
void nxt_os_init(void);

/**
 * @brief Start the NXT RTOS scheduler (bootstrap).
 *
 * This function triggers SVC-based transition into kernel mode
 * and starts the first scheduled task.
 *
 * ⚠ This function NEVER returns.
 */
void nxt_os_start(void);



/* =========================================================
 * TEST / DEBUG APIs
 * =========================================================
 */

/**
 * @brief Simple test syscall
 *
 * Used for validating syscall pipeline:
 * - SVC trigger
 * - syscall dispatch
 * - kernel return path
 *
 * @param a test parameter 1
 * @param b test parameter 2
 * @return syscall status result
 */
nxt_api_status_t nxt_test(uint32_t a, uint32_t b);


/* =========================================================
 * SCHEDULER CONTROL APIs
 * =========================================================
 */

/**
 * @brief Yield CPU to next ready task
 *
 * Forces context switch to scheduler.
 */
nxt_api_status_t nxt_yield(void);


/**
 * @brief Delay current task for specified milliseconds
 *
 * @param ms delay duration in milliseconds
 */
nxt_api_status_t nxt_delay(uint32_t ms);


/* =========================================================
 * TASK MANAGEMENT APIs
 * =========================================================
 */

/**
 * @brief Create a new RTOS task.
 *
 * This API creates and registers a task with the scheduler.
 *
 * NOTE:
 * - TCB and stack memory may be allocated by user or kernel
 * - Task is placed into READY state after creation
 *
 * @param tcb              Task control block pointer
 * @param entry            Task entry function
 * @param arg              Argument passed to task entry
 * @param stack            Pointer to stack memory
 * @param stack_size_words Stack size in 32-bit words
 * @param priority         Task priority (higher = more important)
 *
 * @return Syscall status result
 */
nxt_api_status_t nxt_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
);


/**
 * @brief Delete a task
 *
 * @param tcb Task to delete
 */
nxt_api_status_t nxt_task_delete(void *tcb);


/**
 * @brief Suspend a task
 *
 * @param tcb Task to suspend
 */
nxt_api_status_t nxt_task_suspend(void *tcb);


/**
 * @brief Resume a suspended task
 *
 * @param tcb Task to resume
 */
nxt_api_status_t nxt_task_resume(void *tcb);

/* =========================================================
 * MUTEX APIs
 * ========================================================= */
/**
 * @brief Create and initialize a mutex object.
 *
 * The mutex is initialized in the unlocked state and has no owner.
 *
 * @param  mutex Pointer to the mutex control block.
 */
nxt_api_status_t nxt_mutex_create(void *mutex);

/**
 * @brief Acquire a mutex.
 *
 * Attempts to acquire ownership of the specified mutex.
 *
 * @param  mutex    Pointer to the mutex control block.
 * @param  timeout Maximum number of scheduler ticks to wait.
 */
nxt_api_status_t nxt_mutex_lock(void *mutex, uint32_t timeout);

/**
 * @brief Release a mutex.
 *
 * Releases ownership of the specified mutex.
 * 
 * @param  mutex Pointer to the mutex control block.
 */
nxt_api_status_t nxt_mutex_unlock(void *mutex);

/* =========================================================
 * FUTURE EXTENSIONS (placeholders)
 * =========================================================
 *
 * These are reserved for future kernel features:
 *
 * - IPC (inter-process communication)
 * - mutex / semaphore syscalls
 * - file system calls
 * - device driver access
 * - secure boot / firmware download
 *
 * You can safely extend without breaking ABI.
 */


/* Example placeholders (not implemented yet)
nxt_api_status_t nxt_mutex_lock(void *mutex);
nxt_api_status_t nxt_mutex_unlock(void *mutex);
nxt_api_status_t nxt_ipc_send(void *msg);
nxt_api_status_t nxt_ipc_recv(void *msg);
*/


#ifdef __cplusplus
}
#endif

#endif /* NXT_API_H */