/******************************************************************************
 * @file    nxt_kernel.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Privileged kernel lifecycle and syscall-handler interface.
 *
 * @details
 * Declares kernel initialization, scheduler launch, system-tick processing,
 * critical-section control, state queries, and the internal handlers selected
 * by the syscall dispatch table for tasks, mutexes, timers, and event flags.
 *
 * @note
 * Syscall handlers interpret nxt_syscall_req_t argument slots according to the
 * operation and may write results back through req->value.
 *
 * @warning
 * This is not an application API. Callers must enter through the validated
 * syscall layer unless they are trusted privileged kernel code.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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
 *        â†“
 *   Syscall Layer (nxt_syscall)
 *        â†“
 *   Kernel Dispatcher
 *        â†“
 *   THIS KERNEL INTERFACE
 *        â†“
 *   Subsystems (task, scheduler, memory, etc.)
 *
 * =========================================================
 */

/* ============================================================================
 * KERNEL STATE
 * ============================================================================ */
/** @brief Kernel lifecycle state. */
typedef enum
{
    NXT_KERNEL_INITIALIZED = 0, /**< Subsystems initialized; bootstrap pending. */
    NXT_KERNEL_STARTED, /**< Bootstrap syscall has been entered. */
    NXT_KERNEL_RUNNING, /**< First syscall transition marked normal operation. */
    NXT_KERNEL_STOPPED, /**< Initial or stopped state. */
} nxt_kernel_state_t;

/* =========================================================
 * KERNEL LIFECYCLE
 * ========================================================= */

/**
 * @brief Initializes kernel subsystems and creates the idle task.
 *
 * Initializes the scheduler, timeout manager, CPU statistics, port, and
 * optional tracing, then sets INITIALIZED before creating the idle task.
 *
 * @note Initializes the object registry before scheduler/idle-task creation.
 */
void nxt_kernel_init(void);

/**
 * @brief Starts bootstrap and transfers control to the first scheduled task.
 *
 * @warning Requires the INITIALIZED state and must not return. An invalid state
 *          or unexpected bootstrap return causes a kernel panic.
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
 * @brief Handles a task-creation syscall request.
 * @param[in,out] req Valid request whose args.a points to
 *                    nxt_task_create_params_t.
 * @retval NXT_KERNEL_INVALID_PARAM Required request, parameter, entry, stack,
 *                                  or TCB pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_task_create().
 * @note The local privilege-policy helper is currently not enforced.
 */
nxt_kernel_status_t nxt_kernel_task_create(nxt_syscall_req_t *req);

/**
 * @brief Removes a task from scheduling and destroys its object registration.
 * @param[in,out] req Request containing the target task pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM @p req is NULL.
 * @return Validation, state, scheduler, or object-destruction status.
 */
nxt_kernel_status_t nxt_kernel_task_destroy(nxt_syscall_req_t *req);

/**
 * @brief Suspends the task referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_tcb_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM @p req is NULL.
 * @return Object-validation error or NXT_KERNEL_OK after scheduler suspension.
 * @warning A NULL args.a value is dereferenced before it can be validated.
 */
nxt_kernel_status_t nxt_kernel_task_suspend(nxt_syscall_req_t *req);

/**
 * @brief Resumes the task referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_tcb_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM @p req is NULL.
 * @return Object-validation error or NXT_KERNEL_OK after scheduler resumption.
 * @warning A NULL args.a value is dereferenced before it can be validated.
 */
nxt_kernel_status_t nxt_kernel_task_resume(nxt_syscall_req_t *req);

/**
 * @brief Handles a yield request.
 * @param[in,out] req Ignored request pointer.
 * @retval NXT_KERNEL_SYSBLOCK Always.
 * @note The current implementation reads CPU registers for diagnostics but
 *       does not invoke the scheduler directly.
 */
nxt_kernel_status_t nxt_kernel_task_yield(nxt_syscall_req_t *req);

/**
 * @brief Delays the current task by the tick count in req->args.a.
 * @param[in,out] req Request containing the relative delay in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM @p req is NULL.
 * @retval NXT_KERNEL_OK Zero delay or successful scheduler delay request.
 * @warning The current scheduler task is assumed non-NULL.
 */
nxt_kernel_status_t nxt_kernel_task_delay(nxt_syscall_req_t *req);

/* =========================================================
 * Mutex
 * ========================================================= */
/**
 * @brief Creates the mutex referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_mutex_t pointer in args.a.
 * @retval NXT_KERNEL_NULL_PTR @p req is NULL.
 * @retval NXT_KERNEL_BAD_MAGIC Request magic is invalid.
 * @retval NXT_KERNEL_INVALID_PARAM Mutex pointer is NULL.
 * @return Status returned by __nxt_internal_mutex_init().
 */
nxt_kernel_status_t nxt_kernel_mutex_create(nxt_syscall_req_t *req);

/**
 * @brief Locks a mutex using the timeout in req->args.b.
 * @param[in,out] req Request with mutex in args.a and timeout in args.b.
 * @retval NXT_KERNEL_NULL_PTR @p req is NULL.
 * @retval NXT_KERNEL_BAD_MAGIC Request magic is invalid.
 * @retval NXT_KERNEL_INVALID_PARAM Mutex pointer is NULL.
 * @retval NXT_KERNEL_INVALID_CONTEXT No current task exists.
 * @return Status returned by __nxt_internal_mutex_lock().
 * @note Stores @p req in the current task's pending_syscall field before the
 *       internal lock attempt, including attempts that do not block.
 */
nxt_kernel_status_t nxt_kernel_mutex_lock(nxt_syscall_req_t *req);

/**
 * @brief Unlocks the mutex referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_mutex_t pointer in args.a.
 * @retval NXT_KERNEL_NULL_PTR @p req is NULL.
 * @retval NXT_KERNEL_BAD_MAGIC Request magic is invalid.
 * @retval NXT_KERNEL_INVALID_PARAM Mutex pointer is NULL.
 * @return Status returned by __nxt_internal_mutex_unlock().
 */
nxt_kernel_status_t nxt_kernel_mutex_unlock(nxt_syscall_req_t *req);

/* =========================================================
 * Software Timer
 * ========================================================= */
/**
 * @brief Creates a software timer from parameters referenced by req->args.a.
 * @param[in,out] req Request pointing to nxt_timer_create_params_t.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_create().
 */
nxt_kernel_status_t nxt_kernel_timer_create(nxt_syscall_req_t *req);

/**
 * @brief Deletes the timer referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_delete().
 */
nxt_kernel_status_t nxt_kernel_timer_destroy(nxt_syscall_req_t *req);

/**
 * @brief Starts the timer referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_start().
 */
nxt_kernel_status_t nxt_kernel_timer_start(nxt_syscall_req_t *req);

/**
 * @brief Restarts the timer referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_restart().
 */
nxt_kernel_status_t nxt_kernel_timer_restart(nxt_syscall_req_t *req);

/**
 * @brief Stops the timer referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_stop().
 */
nxt_kernel_status_t nxt_kernel_timer_stop(nxt_syscall_req_t *req);

/**
 * @brief Changes a timer's period to req->args.b.
 * @param[in,out] req Request with timer in args.a and new period in args.b.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_timer_change_period().
 */
nxt_kernel_status_t nxt_kernel_timer_change_period(nxt_syscall_req_t *req);

/**
 * @brief Writes a timer's current state to req->value.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_OK State written.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 */
nxt_kernel_status_t nxt_kernel_timer_get_status(nxt_syscall_req_t *req);

/**
 * @brief Writes a timer's remaining tick count to req->value.
 * @param[in,out] req Request containing an nxt_timer_t pointer in args.a.
 * @retval NXT_KERNEL_OK Remaining count written.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 */
nxt_kernel_status_t nxt_kernel_timer_get_remaining(nxt_syscall_req_t *req);


/* =========================================================
 * EVENT FLAGS
 * ========================================================= */

/**
 * @brief Creates the event-flags object referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_event_flags_t pointer.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_init().
 */
nxt_kernel_status_t nxt_kernel_event_flags_create(nxt_syscall_req_t *req);

/**
 * @brief Deletes the event-flags object referenced by req->args.a.
 * @param[in,out] req Request containing an nxt_event_flags_t pointer.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_delete().
 */
nxt_kernel_status_t nxt_kernel_event_flags_destroy(nxt_syscall_req_t *req);

/**
 * @brief Sets bits from req->args.b on the event object in req->args.a.
 * @param[in,out] req Request containing the event pointer and bit mask.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_set().
 */
nxt_kernel_status_t nxt_kernel_event_flags_set(nxt_syscall_req_t *req);

/**
 * @brief Clears bits from req->args.b on the event object in req->args.a.
 * @param[in,out] req Request containing the event pointer and bit mask.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_clear().
 */
nxt_kernel_status_t nxt_kernel_event_flags_clear(nxt_syscall_req_t *req);

/**
 * @brief Waits for event flags using request arguments a through d.
 * @param[in,out] req Request containing event, mask, option, and timeout.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_INVALID_CONTEXT No current task exists.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_wait().
 * @note The current task retains @p req in pending_syscall for blocking
 *       completion and wakeup processing.
 */
nxt_kernel_status_t nxt_kernel_event_flags_wait(nxt_syscall_req_t *req);

/**
 * @brief Writes the current event bit mask to req->value.
 * @param[in,out] req Request containing the event pointer in args.a.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @return Status returned by __nxt_internal_event_flags_get(); req->value is
 *         modified only on success.
 */
nxt_kernel_status_t nxt_kernel_event_flags_get(nxt_syscall_req_t *req);

/**
 * @brief Copies the event object's flags field directly to req->value.
 * @param[in,out] req Request containing the event pointer in args.a.
 * @retval NXT_KERNEL_OK Field copied.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL.
 * @retval NXT_KERNEL_DENIED Request magic is invalid.
 * @note This does not invoke the event-flags query helper.
 */
nxt_kernel_status_t nxt_kernel_event_flags_get_status(nxt_syscall_req_t *req);

/* =========================================================
 * DEFAULT CALL
 * ========================================================= */
/**
 * @brief Handles an unimplemented syscall table entry.
 * @param[in,out] req Ignored request pointer.
 * @retval NXT_KERNEL_UNSUPPORTED Always.
 */
nxt_kernel_status_t nxt_kernel_default(nxt_syscall_req_t *req);


/* =========================================================
 * SYSTEM TICK
 * ========================================================= */

/**
 * @brief Advances kernel time and all tick-driven subsystems.
 *
 * Enters a critical section, increments the wrapping 32-bit tick, updates the
 * scheduling policy, delayed tasks, time slicing, and timeouts, and optionally
 * records a periodic trace event before restoring interrupt state.
 *
 * @warning Intended for the system-tick interrupt path. Its callees must obey
 *          interrupt-context restrictions.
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
 * @brief Disables maskable interrupts and enters a nested critical section.
 * @return PRIMASK value observed before interrupts were disabled.
 * @note Pass the returned value to the matching nxt_kernel_exit_critical().
 */
uint32_t nxt_kernel_enter_critical(void);

/**
 * @brief Leaves a nested critical section and conditionally restores PRIMASK.
 * @param[in] state Value returned by the matching critical-section entry.
 * @note PRIMASK is restored only when the global nesting count reaches zero.
 * @warning Calling without a matching entry underflows the nesting counter and
 *          can leave interrupts disabled indefinitely.
 */
void nxt_kernel_exit_critical(uint32_t state);

/* =========================================================
 * KERNEL STATE CONTROL
 * ========================================================= */

/** @brief Sets the global lifecycle state to NXT_KERNEL_RUNNING. */
void nxt_kernel_set_running(void);

/**
 * @brief Gets the current kernel lifecycle state.
 * @return Current value of nxt_kernel_state_t.
 */

nxt_kernel_state_t nxt_kernel_get_state(void);

/**
 * @brief Gets the wrapping kernel tick counter.
 * @return Current 32-bit tick value.
 * @note The read is not enclosed in a critical section.
 */
uint32_t nxt_kernel_get_tick(void);

/** @brief Copy the current tick into the syscall result. */
nxt_kernel_status_t nxt_kernel_read_tick(nxt_syscall_req_t *req);


/*==============================================================================
 *                          SEMAPHORE SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the semaphore init syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_create(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore take syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_take(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore give syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_give(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore get count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_get_count(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore get max count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_get_max_count(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_reset(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_destroy(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the semaphore get waiter count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_semaphore_get_waiter_count(
    nxt_syscall_req_t *req
);


/*==============================================================================
 *                            QUEUE SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the queue create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_create(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_destroy(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_send(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_receive(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue peek syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_peek(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_reset(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue get count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_get_count(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue get free syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_get_free(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_is_empty(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_is_full(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the queue get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_queue_get_stats(
    nxt_syscall_req_t *req
);


/*==============================================================================
 *                           MAILBOX SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the mailbox create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_create(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_send(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_receive(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox peek syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_peek(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox clear syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_clear(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox get state syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_get_state(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mailbox get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mailbox_get_stats(
    nxt_syscall_req_t *req
);


/*==============================================================================
 *                        STREAM BUFFER SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the stream buffer init syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_create(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_reset(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_send(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_receive(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer bytes available syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_bytes_available(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer space available syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_space_available(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer capacity syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_capacity(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_is_empty(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the stream buffer is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_stream_buffer_is_full(
    nxt_syscall_req_t *req
);


/*==============================================================================
 *                           MEMPOOL SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the mempool create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_create(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_destroy(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool alloc syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_alloc(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool free syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_free(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_reset(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_get_stats(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool get block size syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_get_block_size(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool get block count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_get_block_count(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool get free blocks syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_get_free_blocks(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool get used blocks syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_get_used_blocks(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_is_empty(
    nxt_syscall_req_t *req
);

/**
 * @brief Handle the mempool is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_mempool_is_full(
    nxt_syscall_req_t *req
);


/*==============================================================================
 *                          CPU STATS SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the cpu stats get syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
nxt_kernel_status_t nxt_kernel_cpu_stats_get(
    nxt_syscall_req_t *req
);


#ifdef __cplusplus
}
#endif

#endif /* NXT_KERNEL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
