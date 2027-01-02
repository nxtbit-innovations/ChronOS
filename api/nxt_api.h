/******************************************************************************
 * @file    nxt_api.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Public user-space API for the NxtCore-SRT kernel.
 *
 * @details
 * This header exposes SVC-backed lifecycle, task, synchronization, timer,
 * IPC and memory-pool services. Public declarations are grouped here by
 * component, with matching wrapper implementations in nxt_api.c. Component
 * headers provide the control-block types and private kernel declarations.
 * Task calls use Thread mode with interrupts enabled. Once the kernel is
 * running, trusted peripheral ISRs may read ticks, give or immediately take
 * a semaphore, set event flags, or send to a queue with NXT_NO_WAIT. See
 * each service for its ISR limits.
 *
 * Objects and task stacks supplied through this API use caller-owned storage.
 * That storage must remain valid for the complete lifetime of the associated
 * kernel object or task.
 *
 * Typical startup:
 * @code
 * nxt_os_init();
 *
 * if (nxt_task_create(tcb, task_entry, task_arg, task_name,
 *                     stack, stack_words, priority) == NXT_SYSCALL_OK)
 * {
 *     nxt_os_start();
 * }
 * @endcode
 *
 * @note All public functions return nxt_api_status_t. Object lifecycle names
 *       use create/destroy; OS startup retains init/start.
 *
 * @note Output parameters are valid only when the corresponding service
 *       returns NXT_SYSCALL_OK, unless the function states otherwise.
 *
 * @warning SVC-based services are intended for thread/task context. Blocking
 *          services must not be called from interrupt context.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_API_H
#define NXT_API_H

#ifdef __cplusplus
extern "C" {
#endif

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include <stdint.h>
#include "nxt_syscall.h"

/* Component control-block and statistics types. */
#include "nxt_semaphore.h"
#include "nxt_queue.h"
#include "nxt_mailbox.h"
#include "nxt_stream_buffer.h"
#include "nxt_mempool.h"
#include "nxt_cpu_stats.h"


/*==============================================================================
 *                         PUBLIC TYPE DEFINITIONS
 *============================================================================*/

/**
 * @brief Status returned by a public NxtCore-SRT service.
 *
 * The API preserves the status value placed in the syscall request by the
 * kernel. NXT_SYSCALL_OK denotes successful completion; nonzero values denote
 * a rejected, failed, blocked, or timed-out operation as reported by the
 * underlying service.
 *
 * @note API and syscall status types share the kernel status representation.
 */
typedef nxt_syscall_status_t nxt_api_status_t;


/*==============================================================================
 *                      PUBLIC FUNCTION DECLARATIONS
 *============================================================================*/

/*------------------------------------------------------------------------------
 *                         KERNEL LIFECYCLE API
 *----------------------------------------------------------------------------*/

/**
 * @brief Initialize the NxtCore-SRT kernel.
 *
 * @details
 * Initializes the scheduler, timeout manager, CPU statistics, architecture
 * port, optional tracing, and the idle task. The kernel is left in the
 * initialized state so application tasks and objects can be created before
 * scheduling begins.
 *
 * @pre The kernel must be stopped.
 * @return Initialization status.
 * @retval NXT_KERNEL_OK Initialization completed.
 * @retval NXT_KERNEL_INVALID_CONTEXT Initialization was already performed.
 * @retval NXT_KERNEL_ERR The kernel failed to reach the initialized state.
 *
 * @note Call this function once before creating tasks or starting the kernel.
 *       Repeated initialization returns NXT_KERNEL_INVALID_CONTEXT.
 */
nxt_api_status_t nxt_os_init(void);


/**
 * @brief Start the NxtCore-SRT scheduler.
 *
 * @details
 * Marks the kernel as started, enables tracing when configured, and invokes
 * the bootstrap SVC that selects and restores the first task context.
 *
 * @pre nxt_os_init() must have completed and at least the idle task must be
 *      available to the scheduler.
 *
 * @return Error status if the scheduler cannot start.
 * @retval NXT_KERNEL_INVALID_CONTEXT The kernel is outside the initialized state.
 * @retval NXT_KERNEL_ERR The kernel start routine returned.
 * @warning This function does not return after a successful bootstrap.
 */
nxt_api_status_t nxt_os_start(void);


/*------------------------------------------------------------------------------
 *                           TEST / DEBUG API
 *----------------------------------------------------------------------------*/

/**
 * @brief Execute the public test entry point.
 *
 * @param[in] a First test value; currently ignored.
 * @param[in] b Second test value; currently ignored.
 *
 * @retval NXT_SYSCALL_OK The validated diagnostic syscall completed.
 * @return Validation or context failure when dispatch is rejected.
 */
nxt_api_status_t nxt_test(
    uint32_t a,
    uint32_t b
);


/*------------------------------------------------------------------------------
 *                         SCHEDULER CONTROL API
 *----------------------------------------------------------------------------*/

/**
 * @brief Read the current wrapping kernel tick count.
 * @param[out] tick Destination tick count, written only on success.
 * @return Kernel completion or validation status.
 *
 * @note Callable from a supported peripheral ISR after kernel startup.
 */
nxt_api_status_t nxt_get_tick(
    uint32_t *tick
);


/**
 * @brief Request that the calling task yield the processor.
 *
 * @details
 * Rotates the current priority queue and requests PendSV selection. Higher
 * priority runnable tasks continue to take precedence.
 *
 * @retval NXT_SYSCALL_OK The request completed without a reported error.
 * @return A nonzero status if syscall validation rejects the request.
 *
 * @pre The kernel must be running and the caller must be a valid task.
 */
nxt_api_status_t nxt_yield(void);


/**
 * @brief Delay the calling task for a number of kernel ticks.
 *
 * @details
 * A nonzero delay removes the running task from the ready queue, inserts it
 * into the delayed list, and requests a scheduler decision. The task becomes
 * ready when the kernel tick reaches the calculated wake time. A zero delay
 * returns without changing task state.
 *
 * @param[in] ms Delay value forwarded unchanged to the kernel and interpreted
 *               as kernel ticks. It represents milliseconds only when the
 *               configured tick period is 1 ms.
 *
 * @retval NXT_SYSCALL_OK The zero-delay request completed or the task resumed
 *                        after the requested delay.
 * @return A nonzero status if syscall validation or delay processing fails.
 *
 * @pre The kernel must be running and the caller must be the current task.
 */
nxt_api_status_t nxt_delay(
    uint32_t ms
);


/*------------------------------------------------------------------------------
 *                           TASK MANAGEMENT API
 *----------------------------------------------------------------------------*/

/**
 * @brief Create and register an RTOS task using caller-owned storage.
 *
 * @details
 * Initializes the task control block and initial Cortex-M stack frame, assigns
 * user privilege and the default user-task permission set, registers the task
 * as a kernel object, and places it in the READY state. When called by a task,
 * the new task is owned by its creator.
 *
 * @param[in,out] tcb Pointer to storage for a task control block. The kernel
 *                    clears and initializes this storage.
 * @param[in] entry Task entry function. Returning enters task termination;
 *                  returning while holding a mutex causes a kernel panic.
 * @param[in] arg Argument passed to @p entry in register R0 when the task first
 *                runs. The pointed-to data remains owned by the caller.
 * @param[in] name Optional null-terminated task name. The kernel copies at
 *                 most NXT_OBJECT_NAME_MAX_LEN - 1 bytes when non-NULL.
 * @param[in,out] stack Pointer to the caller-owned task stack buffer.
 * @param[in] stack_size_words Stack capacity in 32-bit words; must be at least
 *                             the kernel minimum of 19 words (context, guard and alignment).
 * @param[in] priority Task priority in the range 0 through
 *                     NXT_CONFIG_MAX_PRIORITY - 1. Higher values have higher
 *                     scheduling priority.
 *
 * @retval NXT_SYSCALL_OK The task was created, registered, and made READY.
 * @return A nonzero status if a pointer, stack size, priority, permission, or
 *         kernel registration check fails.
 *
 * @pre nxt_os_init() must have completed. Runtime callers must hold the task
 *      creation permission.
 *
 * @warning @p tcb and @p stack must remain valid and must not be reused while
 *          the task exists.
 */
nxt_api_status_t nxt_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    const uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
);


/**
 * @brief Request deletion of a task.
 *
 * @param[in] tcb Pointer to the task control block to delete.
 *
 * @retval NXT_SYSCALL_OK The task was removed from scheduling and its object
 *                        registration was destroyed.
 * @return A nonzero status if the task is invalid, in an unsupported state,
 *         owns mutexes, or is the idle task.
 */
nxt_api_status_t nxt_task_destroy(
    void *tcb
);


/**
 * @brief Suspend a task.
 *
 * @details
 * A READY or RUNNING task is removed from its ready queue; a DELAYED task is
 * removed from delay tracking. BLOCKED tasks are rejected. The target enters the suspended
 * list. Suspending the current task requests an immediate scheduling decision.
 *
 * @param[in,out] tcb Pointer to a valid task control block accessible to the
 *                    caller.
 *
 * @retval NXT_SYSCALL_OK The request passed validation and the scheduler was
 *                        asked to suspend the task.
 * @return A nonzero status if the object or caller permissions are invalid.
 *
 * @pre The target must be a registered task object.
 */
nxt_api_status_t nxt_task_suspend(
    void *tcb
);


/**
 * @brief Resume a suspended task.
 *
 * @details
 * Moves a suspended task to the tail of its priority ready queue. If the
 * resumed task has a higher priority than the current task, the scheduler is
 * invoked immediately. A target that is not suspended returns an invalid-state error.
 *
 * @param[in,out] tcb Pointer to a valid task control block accessible to the
 *                    caller.
 *
 * @retval NXT_SYSCALL_OK A suspended target was made ready.
 * @return A nonzero status if the object or caller permissions are invalid.
 *
 * @pre The target must be a registered task object.
 */
nxt_api_status_t nxt_task_resume(
    void *tcb
);


/*------------------------------------------------------------------------------
 *                                MUTEX API
 *----------------------------------------------------------------------------*/

/**
 * @brief Create and initialize a recursive mutex object.
 *
 * @details
 * Initializes the caller-provided control block as unlocked, with no owner and
 * a recursion count of zero, then registers it as a kernel object.
 *
 * @param[in,out] mutex Pointer to caller-owned nxt_mutex_t storage.
 *
 * @retval NXT_SYSCALL_OK The mutex was initialized and registered.
 * @return A nonzero status if the pointer, permission, or object registration
 *         check fails.
 *
 * @warning The control block must remain valid until the mutex is no longer
 *          used. No public mutex-deletion service is provided by this API.
 * @note Creation accepts uninitialized writable storage and rejects live objects.
 */
nxt_api_status_t nxt_mutex_create(
    void *mutex
);


/**
 * @brief Acquire a mutex, optionally blocking the calling task.
 *
 * @details
 * An unlocked mutex is assigned to the caller immediately. Re-locking a mutex
 * already owned by the caller increments its recursion count. If another task
 * owns the mutex, the caller either receives a busy status for NXT_NO_WAIT or
 * is placed in the mutex wait queue until ownership is transferred or the
 * timeout expires.
 *
 * @param[in,out] mutex Pointer to a valid mutex control block.
 * @param[in] timeout Maximum wait in kernel ticks. Use NXT_NO_WAIT for an
 *                    immediate attempt or NXT_WAIT_FOREVER to disable timeout
 *                    expiration.
 *
 * @retval NXT_SYSCALL_OK The caller acquired the mutex.
 * @return A nonzero status if the mutex is busy for a nonblocking request, the
 *         wait expires, the object is invalid, or the context is invalid.
 *
 * @warning This blocking service must be called from task context.
 */
nxt_api_status_t nxt_mutex_lock(
    void *mutex,
    uint32_t timeout
);


/**
 * @brief Release one level of ownership of a mutex.
 *
 * @details
 * For a recursively acquired mutex, only the recursion count is decremented.
 * On the final release, ownership is transferred directly to the first waiting
 * task, which is made READY, or the mutex becomes unlocked when no task waits.
 * A transfer may trigger a scheduling decision.
 *
 * @param[in,out] mutex Pointer to a valid mutex control block.
 *
 * @retval NXT_SYSCALL_OK One ownership level was released.
 * @return A nonzero status if the object is invalid, the caller is not a task,
 *         or the caller does not own the mutex.
 */
nxt_api_status_t nxt_mutex_unlock(
    void *mutex
);


/*------------------------------------------------------------------------------
 *                           SOFTWARE TIMER API
 *----------------------------------------------------------------------------*/

/**
 * @brief Create a stopped software timer using caller-owned storage.
 *
 * @param[in,out] timer Pointer to the timer control block to initialize.
 * @param[in] mode NXT_TIMER_ONE_SHOT or NXT_TIMER_PERIODIC.
 * @param[in] period_tick Nonzero expiration period in kernel ticks.
 * @param[in] callback Non-NULL function invoked when the timer expires.
 * @param[in] argument Opaque argument passed to @p callback; ownership remains
 *                     with the caller.
 *
 * @retval NXT_SYSCALL_OK The timer was initialized in NXT_TIMER_STOPPED state
 *                        and registered.
 * @return A nonzero status if an argument, permission, or registration check
 *         fails.
 *
 * @note Timer creation is restricted to bootstrap or kernel tasks. User tasks
 *       cannot register callbacks that would execute in privileged tick context.
 * @warning The timer and callback argument storage must remain valid until the
 *          timer is deleted.
 * @warning Timer callbacks execute from kernel tick timeout processing while a
 *          kernel critical section is active. A callback must be short and
 *          must not block, invoke SVC-based APIs, or wait for synchronization.
 */
nxt_api_status_t nxt_timer_create(
    nxt_timer_t             *timer,
    nxt_timer_mode_t         mode,
    uint32_t                 period_tick,
    nxt_timer_callback_t     callback,
    void                    *argument
);


/**
 * @brief Stop and delete a software timer.
 *
 * @param[in,out] timer Pointer to a valid timer control block.
 *
 * @retval NXT_SYSCALL_OK The timer was stopped, unregistered, and invalidated.
 * @return A nonzero status if the timer object or caller permission is invalid.
 *
 * @post The control block must be passed to nxt_timer_create() before reuse.
 */
nxt_api_status_t nxt_timer_destroy(
    nxt_timer_t *timer
);


/**
 * @brief Start a software timer from its configured period.
 *
 * @param[in,out] timer Pointer to a valid timer control block.
 *
 * @retval NXT_SYSCALL_OK The timer is running. Starting an already-running
 *                        timer also returns success without changing its
 *                        current expiration time.
 * @return A nonzero status if the timer object or caller permission is invalid.
 */
nxt_api_status_t nxt_timer_start(
    nxt_timer_t *timer
);


/**
 * @brief Stop a software timer.
 *
 * @param[in,out] timer Pointer to a valid timer control block.
 *
 * @retval NXT_SYSCALL_OK The timer is stopped. Stopping an already-stopped
 *                        timer also succeeds.
 * @return A nonzero status if the timer object or caller permission is invalid.
 */
nxt_api_status_t nxt_timer_stop(
    nxt_timer_t *timer
);


/**
 * @brief Restart a software timer from its full configured period.
 *
 * @details
 * Stops the timer if necessary and inserts a new timeout relative to the
 * current kernel tick.
 *
 * @param[in,out] timer Pointer to a valid timer control block.
 *
 * @retval NXT_SYSCALL_OK The timer was restarted.
 * @return A nonzero status if the timer object or caller permission is invalid.
 */
nxt_api_status_t nxt_timer_restart(
    nxt_timer_t *timer
);


/**
 * @brief Change a software timer period.
 *
 * @details
 * Stores the new period. If the timer is running, its current timeout is
 * cancelled and restarted using the new period; a stopped timer remains
 * stopped.
 *
 * @param[in,out] timer Pointer to a valid timer control block.
 * @param[in] period_tick Nonzero new period in kernel ticks.
 *
 * @retval NXT_SYSCALL_OK The period was changed.
 * @return A nonzero status if the timer is invalid, @p period_tick is zero, or
 *         the caller lacks permission.
 */
nxt_api_status_t nxt_timer_change_period(
    nxt_timer_t *timer,
    uint32_t period_tick
);


/**
 * @brief Get the current software timer state.
 *
 * @param[in] timer Pointer to a valid timer control block.
 * @param[out] state Non-NULL pointer that receives NXT_TIMER_STOPPED or
 *                   NXT_TIMER_RUNNING when the service succeeds.
 *
 * @retval NXT_SYSCALL_OK @p state contains the timer state.
 * @return A nonzero status if the timer object or caller permission is invalid.
 *
 * @retval NXT_KERNEL_NULL_PTR The output pointer is NULL. Errors preserve output.
 */
nxt_api_status_t nxt_timer_get_state(
    nxt_timer_t *timer,
    nxt_timer_state_t *state
);


/**
 * @brief Get the number of ticks remaining before timer expiration.
 *
 * @param[in] timer Pointer to a valid timer control block.
 * @param[out] remaining Non-NULL pointer that receives the remaining kernel
 *                       ticks. A stopped or already-expired timer yields zero.
 *
 * @retval NXT_SYSCALL_OK @p remaining contains the remaining tick count.
 * @return A nonzero status if the timer object or caller permission is invalid.
 *
 * @retval NXT_KERNEL_NULL_PTR The output pointer is NULL. Errors preserve output.
 */
nxt_api_status_t nxt_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining
);


/*------------------------------------------------------------------------------
 *                              EVENT FLAGS API
 *----------------------------------------------------------------------------*/

/**
 * @brief Create an event-flags object using caller-owned storage.
 *
 * @details
 * Initializes the current flag value to zero, initializes the FIFO wait list,
 * and configures the object to wake one matching waiter at a time.
 *
 * @param[in,out] event Pointer to the event-flags control block to initialize.
 *
 * @retval NXT_SYSCALL_OK The object was initialized and registered.
 * @return A nonzero status if the pointer, permission, or registration check
 *         fails.
 *
 * @warning Storage must remain valid until nxt_event_flags_destroy() completes.
 * @note Creation validates writable storage and rejects an existing live object.
 */
nxt_api_status_t nxt_event_flags_create(
    nxt_event_flags_t *event
);


/**
 * @brief Delete an event-flags object and cancel its pending waits.
 * @param[in,out] event Registered event-flags object to delete.
 * @return Kernel completion or validation status.
 */
nxt_api_status_t nxt_event_flags_destroy(
    nxt_event_flags_t *event
);


/**
 * @brief Atomically set one or more event bits.
 *
 * @details
 * ORs @p flags into the current value, evaluates waiters in FIFO order, and
 * makes the first matching task READY. Bits consumed by a waiter that selected
 * NXT_EVENT_AUTO_CLEAR are cleared before scheduling is reconsidered.
 *
 * @param[in,out] event Pointer to a valid event-flags object.
 * @param[in] flags Bit mask to set. Bits already set remain set.
 *
 * @retval NXT_SYSCALL_OK The bits were set and matching waiters were processed.
 * @return A nonzero status if the object or caller permission is invalid.
 *
 * @note Peripheral ISR calls support at most NXT_EVENT_FLAGS_ISR_MAX_WAITERS
 * enrolled waiters. Larger lists return NXT_KERNEL_UNSUPPORTED_OP.
 */
nxt_api_status_t nxt_event_flags_set(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags
);


/**
 * @brief Atomically clear one or more event bits.
 *
 * @param[in,out] event Pointer to a valid event-flags object.
 * @param[in] flags Bit mask to clear. Other bits are preserved.
 *
 * @retval NXT_SYSCALL_OK The requested bits were cleared.
 * @return A nonzero status if the object or caller permission is invalid.
 *
 * @note Clearing bits does not wake waiting tasks.
 */
nxt_api_status_t nxt_event_flags_clear(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags
);


/**
 * @brief Wait until an event-bit condition is satisfied or times out.
 *
 * @details
 * If the condition is already true, the function completes immediately.
 * Otherwise, the current task is placed in the object's wait list, marked
 * BLOCKED, and removed from scheduling until a matching set operation or the
 * timeout makes it READY.
 *
 * @param[in,out] event Pointer to a valid event-flags object.
 * @param[in] flags Nonzero mask of requested event bits.
 * @param[in] option Bitwise combination selecting the condition and clearing
 *                   behavior. NXT_EVENT_WAIT_ALL requires all requested bits;
 *                   otherwise WAIT_ANY behavior is used. Include
 *                   NXT_EVENT_AUTO_CLEAR to consume matched bits; otherwise
 *                   the bits remain set.
 * @param[in] timeout Maximum wait in kernel ticks. NXT_WAIT_FOREVER disables
 *                    timeout expiration. Zero polls immediately without blocking.
 *
 * @retval NXT_SYSCALL_OK The requested condition was satisfied.
 * @return A nonzero status if the wait times out or the arguments, object,
 *         permissions, or calling context are invalid.
 *
 * @warning This service blocks and must be called from task context.
 */
nxt_api_status_t nxt_event_flags_wait(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags,
    uint32_t option,
    uint32_t timeout
);


/**
 * @brief Read the current event-bit value.
 *
 * @param[in] event Pointer to a valid event-flags object.
 * @param[out] flags Pointer that receives the current bits on success. The
 *                   pointer may be NULL to discard the queried value.
 *
 * @retval NXT_SYSCALL_OK The query completed; when non-NULL, @p flags contains
 *                        the current bit mask.
 * @return A nonzero status if the object or caller permission is invalid.
 */
nxt_api_status_t nxt_event_flags_get(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t *flags
);


/*==============================================================================
 *                                SEMAPHORE API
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
 * @retval NXT_KERNEL_OK Semaphore initialized successfully.
 * @retval NXT_KERNEL_NULL_PTR @p sem is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM @p max_count is zero or
 * @p initial_count exceeds it.
 * @return An error returned by nxt_object_init().
 *
 * @note Public initialization registers the object and rejects live recreation.
 */
nxt_api_status_t nxt_semaphore_create(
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
 * If a token is available, the count is decremented immediately.
 *
 * @param[in,out] sem     Semaphore to take.
 * @param[in]     timeout NXT_NO_WAIT, NXT_WAIT_FOREVER, or a tick count.
 *
 * @retval NXT_KERNEL_OK A token was consumed immediately, or the stored waiter
 * result was changed to success before execution resumed.
 * @retval NXT_KERNEL_TIMEOUT No token was available for NXT_NO_WAIT, or the
 * finite wait expired.
 * @retval NXT_KERNEL_INVALID_CONTEXT Blocking is unavailable in this context.
 * @retval NXT_KERNEL_INVALID_PARAM The requested finite wait exceeds INT32_MAX.
 * @return An object-validation error for an invalid semaphore.

 *
 * @note Supported in peripheral ISR context. Bootstrap and ISR callers must use NXT_NO_WAIT.
 */
nxt_api_status_t nxt_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout
);


/**
 * @brief Give one semaphore token.
 *
 * If a task is waiting, one waiting task is released.
 *
 * Otherwise the semaphore count is incremented, unless it is already at
 * max_count.
 *
 * @param[in,out] sem Semaphore to give.
 *
 * @retval NXT_KERNEL_OK One waiter was removed or count was incremented.
 * @retval NXT_KERNEL_ERR No waiter exists and count is already max_count.
 * @return An object-validation error for an invalid semaphore.
 *
 * @retval NXT_KERNEL_INVALID_CONTEXT The caller is in an unsupported context.
 *
 * @note Callable from tasks and trusted peripheral ISRs once the kernel is
 * running. Disable and quiesce the IRQ before destroying or reusing its
 * semaphore. A waiting task receives the token directly.
 */
nxt_api_status_t nxt_semaphore_give(
    nxt_semaphore_t *sem
);


/**
 * @brief Get current semaphore count.
 *
 * @param[in]  sem   Semaphore to query.
 * @param[out] count Destination for the current token count.
 *
 * @retval NXT_KERNEL_OK Count was written.
 * @retval NXT_KERNEL_NULL_PTR @p count or @p sem is NULL.
 * @return An object-validation error for an invalid semaphore.
 */
nxt_api_status_t nxt_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
);


/**
 * @brief Get semaphore maximum count.
 *
 * @param[in]  sem       Semaphore to query.
 * @param[out] max_count Destination for the configured maximum count.
 *
 * @retval NXT_KERNEL_OK Maximum count was written.
 * @retval NXT_KERNEL_NULL_PTR @p max_count or @p sem is NULL.
 * @return An object-validation error for an invalid semaphore.
 */
nxt_api_status_t nxt_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count
);


/**
 * @brief Reset semaphore count to zero.
 *
 * @param[in,out] sem Semaphore to reset.
 *
 * @retval NXT_KERNEL_OK Count was set to zero.
 * @return NXT_KERNEL_NULL_PTR or another object-validation error.
 *
 * @warning Existing waiters and their wait results are left unchanged.
 */
nxt_api_status_t nxt_semaphore_reset(
    nxt_semaphore_t *sem
);


/**
 * @brief Destroys an unused semaphore object.
 *
 * @param[in,out] sem Semaphore to destroy.
 *
 * @retval NXT_KERNEL_OK Object was unregistered and invalidated.
 * @retval NXT_KERNEL_BUSY One or more tasks remain in wait_list.
 * @return NXT_KERNEL_NULL_PTR or another object-validation/destruction error.
 *
 * @pre The semaphore must have completed public initialization.
 * @warning No storage is released and no waiter is cancelled.
 */
nxt_api_status_t nxt_semaphore_destroy(
    nxt_semaphore_t *sem
);


/**
 * @brief Create a semaphore with a maximum count of one.
 *
 * @param[out] sem Caller-owned semaphore storage.
 * @param[in] initial_state True to start with one token, false to start empty.
 * @param[in] privilege Required object privilege.
 * @param[in] permission Object permission mask.
 * @param[in] flags Object flags.
 *
 * @return Semaphore creation status.
 */
nxt_api_status_t nxt_binary_semaphore_create(
    nxt_semaphore_t *sem,
    bool initial_state,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
);

/**
 * @brief Read the number of tasks waiting on a semaphore.
 * @param[in] sem Registered component control block.
 * @param[out] count Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_semaphore_get_waiter_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
);


/*==============================================================================
 *                                  QUEUE API
 *============================================================================*/

/**
 * @brief Initializes and registers a statically backed queue.
 *
 * @param[out] queue      Queue control block to initialize.
 * @param[in]  buffer     Storage for at least @p item_size multiplied by
 *                        @p item_count bytes.
 * @param[in]  item_size  Nonzero size of each item in bytes.
 * @param[in]  item_count Nonzero number of item slots.
 *
 * @retval NXT_KERNEL_OK Queue metadata, ring state, wait lists, and optional
 * statistics were initialized and the object was registered.
 * @retval NXT_KERNEL_INVALID_PARAM A required pointer is NULL, or either size
 * is zero.
 * @return An object initialization or registration error.
 *
 * @pre The object registry must be initialized. The multiplication of
 * @p item_size and @p item_count must be representable and @p buffer must have
 * that many writable bytes.
 * @warning Recreating an already registered queue can corrupt the object
 * registry. This function provides no synchronization.
 */
nxt_api_status_t nxt_queue_create(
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
 * @retval NXT_KERNEL_OK Queue metadata was unregistered and invalidated.
 * @return NXT_KERNEL_NULL_PTR or an object-validation/destruction error.
 *
 * @note The control block, backing buffer, buffered bytes, counters, and wait
 * lists are not erased or released.
 * @warning The caller must ensure no task or interrupt can still access the
 * queue. The function does not process tasks in the reserved wait lists.
 */
nxt_api_status_t nxt_queue_destroy(
    nxt_queue_t *queue
);

/**
 * @brief Copies one fixed-size item to the FIFO tail.
 *
 * @param[in,out] queue   Destination queue.
 * @param[in]     item    Readable source of queue->item_size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_FULL No slot is available; overflow_count is
 * incremented when statistics are enabled.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @note This operation never blocks, including for nonzero or
 * NXT_WAIT_FOREVER timeout values.
 * @warning @p item must not overlap the destination slot. Concurrent queue
 * access requires external synchronization.
 *
 * @note Peripheral ISR calls require NXT_NO_WAIT and an item size no larger
 * than NXT_QUEUE_ISR_MAX_ITEM_BYTES. A full queue returns NXT_KERNEL_QUEUE_FULL.
 * Queue send does not wake a task. Signal a worker separately if needed.
 */
nxt_api_status_t nxt_queue_send(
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
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_EMPTY No item is available.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @note This operation never blocks, including for nonzero or
 * NXT_WAIT_FOREVER timeout values.
 * @warning @p item must not overlap the source slot. Concurrent queue access
 * requires external synchronization.
 */
nxt_api_status_t nxt_queue_receive(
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
 * @retval NXT_KERNEL_OK Head item copied; queue state and statistics unchanged.
 * @retval NXT_KERNEL_NULL_PTR @p item or @p queue is NULL.
 * @retval NXT_KERNEL_QUEUE_EMPTY No item is available.
 * @return An object-validation error for an invalid or destroyed queue.
 *
 * @warning @p item must not overlap the source slot. Concurrent queue access
 * requires external synchronization.
 */
nxt_api_status_t nxt_queue_peek(
    const nxt_queue_t *queue,
    void *item
);

/**
 * @brief Makes the queue empty by resetting its ring indices.
 *
 * @param[in,out] queue Queue to reset.
 *
 * @retval NXT_KERNEL_OK Head, tail, and used count were reset to zero.
 * @return NXT_KERNEL_NULL_PTR or an object-validation error.
 *
 * @note Buffered bytes, optional statistics, and reserved wait lists are not
 * cleared or otherwise processed.
 */
nxt_api_status_t nxt_queue_reset(
    nxt_queue_t *queue
);

/*==============================================================================
 *                         INFORMATION API
 *============================================================================*/

/**
 * @brief Read the number of queued items.
 * @param[in] queue Registered component control block.
 * @param[out] count Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_queue_get_count(
    const nxt_queue_t *queue,
    uint32_t *count
);

/**
 * @brief Read the number of free queue slots.
 * @param[in] queue Registered component control block.
 * @param[out] free_slots Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_queue_get_free(
    const nxt_queue_t *queue,
    uint32_t *free_slots
);

/**
 * @brief Check whether a queue is empty.
 * @param[in] queue Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_queue_is_empty(
    const nxt_queue_t *queue,
    bool *result
);

/**
 * @brief Check whether a queue is full.
 * @param[in] queue Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_queue_is_full(
    const nxt_queue_t *queue,
    bool *result
);

#if NXT_QUEUE_ENABLE_STATS

/**
 * @brief Copy a consistent queue statistics snapshot.
 * @param[in] queue Registered component control block.
 * @param[out] stats Destination copied statistics snapshot, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_queue_get_stats(
    const nxt_queue_t *queue,
    nxt_queue_stats_t *stats
);

#endif


/*==============================================================================
 *                                 MAILBOX API
 *============================================================================*/

/**
 * @brief Initializes and registers a single-slot mailbox.
 *
 * @param[out] mailbox Caller-owned mailbox object to initialize.
 * @param[in,out] buffer Caller-owned message storage retained by the mailbox.
 * @param[in] size Fixed number of bytes copied by send, receive, and peek.
 *
 * @retval NXT_KERNEL_OK Mailbox initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p buffer is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM @p size is zero.
 * @return An error from object initialization or registration.
 *
 * @note Statistics are cleared and the mailbox starts EMPTY.
 * @warning @p size is not checked against NXT_MAILBOX_MAX_SIZE. The storage at
 *          @p buffer must contain at least @p size bytes for the entire mailbox
 *          lifetime.
 */
nxt_api_status_t nxt_mailbox_create(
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
 * @retval NXT_KERNEL_OK Message copied and state set to FULL.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @return An error from nxt_object_is_valid().
 *
 * @note Sending to a FULL mailbox increments overwrite_count before replacing
 *       the stored bytes. send_count is incremented after every successful copy.
 *
 */
nxt_api_status_t nxt_mailbox_send(
    nxt_mailbox_t *mailbox,
    const void *message,
    uint32_t timeout
);


/**
 * @brief Copies and consumes the current mailbox message.
 * @param[in,out] mailbox Initialized mailbox object.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 * @retval NXT_KERNEL_OK Message copied and state changed to EMPTY.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @retval NXT_KERNEL_TIMEOUT Mailbox is empty; returned immediately.
 * @return An error from nxt_object_is_valid().
 */
nxt_api_status_t nxt_mailbox_receive(
    nxt_mailbox_t *mailbox,
    void *message,
    uint32_t timeout
);


/**
 * @brief Copies the current message without consuming it.
 *
 * @param[in] mailbox Mailbox to inspect.
 * @param[out] message Destination buffer with at least mailbox->size bytes.
 * @return Mailbox read status.
 * @retval NXT_KERNEL_OK Message copied; mailbox remains FULL.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox or @p message is NULL.
 * @retval NXT_KERNEL_TIMEOUT Mailbox is empty.
 * @note The dispatcher validates the mailbox and destination range.
 */
nxt_api_status_t nxt_mailbox_peek(
    nxt_mailbox_t *mailbox,
    void *message
);


/**
 * @brief Marks a mailbox empty and zeroes its backing storage.
 * @param[in,out] mailbox Mailbox to clear.
 * @return Mailbox clear status.
 * @retval NXT_KERNEL_OK State cleared and mailbox->size bytes zeroed.
 * @retval NXT_KERNEL_NULL_PTR @p mailbox is NULL.
 * @pre The backing storage supplied at creation must remain writable.
 */
nxt_api_status_t nxt_mailbox_clear(
    nxt_mailbox_t *mailbox
);


/**
 * @brief Read the mailbox state.
 * @param[in] mailbox Registered component control block.
 * @param[out] state Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mailbox_get_state(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_state_t *state
);


/**
 * @brief Copy a consistent mailbox statistics snapshot.
 * @param[in] mailbox Registered component control block.
 * @param[out] stats Destination copied statistics snapshot, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mailbox_get_stats(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_stats_t *stats
);


/*==============================================================================
 *                              STREAM BUFFER API
 *============================================================================*/

/**
 * @brief Initialize a stream buffer.
 *
 * @param[out] stream       Stream-buffer object to initialize.
 * @param[in]  storage      Caller-provided writable byte storage.
 * @param[in]  storage_size Nonzero storage capacity in bytes.
 *
 * @return Stream creation status.
 * @retval NXT_KERNEL_OK Stream was initialized empty.
 * @retval NXT_KERNEL_INVALID_PARAM A pointer is NULL or size is zero.
 *
 * @note Registers object metadata; backing storage bytes are not erased.
 * @pre @p storage must remain valid for the entire stream-buffer lifetime.
 */
nxt_api_status_t nxt_stream_buffer_create(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
);


/**
 * @brief Reset a stream buffer.
 *
 * All buffered data is discarded.
 *
 * @param[in,out] stream Stream buffer to reset.
 *
 * @return Stream reset status.
 * @retval NXT_KERNEL_OK Indices and count were reset to zero.
 * @retval NXT_KERNEL_INVALID_PARAM Basic pointer/capacity validation failed.
 * @note Backing storage bytes and object metadata are not modified.
 */
nxt_api_status_t nxt_stream_buffer_reset(
    nxt_stream_buffer_t *stream
);


/**
 * @brief Send bytes to a stream buffer.
 * @param[in] stream Registered component control block.
 * @param[in] data Transfer buffer valid for size bytes.
 * @param[in] size Maximum number of bytes to transfer.
 * @param[in] timeout NXT_NO_WAIT; blocking transfer is unsupported.
 * @param[out] transferred Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value. A successful transfer
 *       may be partial or zero bytes.
 */
nxt_api_status_t nxt_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
);


/**
 * @brief Receive bytes from a stream buffer.
 * @param[in] stream Registered component control block.
 * @param[out] data Transfer buffer valid for size bytes.
 * @param[in] size Maximum number of bytes to transfer.
 * @param[in] timeout NXT_NO_WAIT; blocking transfer is unsupported.
 * @param[out] transferred Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value. A successful transfer
 *       may be partial or zero bytes.
 */
nxt_api_status_t nxt_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
);


/**
 * @brief Read the number of available stream bytes.
 * @param[in] stream Registered component control block.
 * @param[out] bytes Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream,
    size_t *bytes
);


/**
 * @brief Read the number of free stream bytes.
 * @param[in] stream Registered component control block.
 * @param[out] space Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream,
    size_t *space
);


/**
 * @brief Read the stream-buffer capacity.
 * @param[in] stream Registered component control block.
 * @param[out] capacity Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream,
    size_t *capacity
);


/**
 * @brief Check whether a stream buffer is empty.
 * @param[in] stream Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream,
    bool *result
);


/**
 * @brief Check whether a stream buffer is full.
 * @param[in] stream Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream,
    bool *result
);


/*==============================================================================
 *                               MEMORY POOL API
 *============================================================================*/

/**
 * @brief Create a memory pool.
 *
 * @param[out] pool Pool object to initialize and register.
 * @param[in,out] memory Caller-owned backing region overwritten with free-list
 *                       links while blocks are free.
 * @param[in] block_count Nonzero number of blocks.
 * @param[in] block_size Nonzero requested bytes per block; rounded upward to
 *                       NXT_MEMPOOL_ALIGNMENT.
 *
 * @retval NXT_KERNEL_OK Pool initialized and registered.
 * @retval NXT_KERNEL_NULL_PTR Any pointer is NULL, or either numeric argument
 *                             is zero in the current implementation.
 * @return An error from nxt_object_register().
 *
 * @warning The API receives no region length. @p memory must be suitably
 *          aligned and provide at least aligned block_size times block_count
 *          bytes. Dispatch validates arithmetic overflow and the full mapped extent.
 * @note The caller owns @p pool and @p memory and must keep both alive until
 *       destroy succeeds. Each block is aligned to NXT_MEMPOOL_ALIGNMENT.
 *       Calls must use an approved task context; allocation accepts only
 *       NXT_NO_WAIT and never blocks.
 */
nxt_api_status_t nxt_mempool_create(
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
 * @retval NXT_KERNEL_NULL_PTR @p pool is NULL.
 * @return Status returned by nxt_object_destroy().
 * @return Pool reset status.
 * @retval NXT_KERNEL_BUSY Blocks remain allocated; the pool is unchanged.
 */
nxt_api_status_t nxt_mempool_destroy(
    nxt_mempool_t *pool
);

/**
 * @brief Allocate one block.
 *
 * @param[in,out] pool Pool from which to allocate.
 * @param[out] block Destination for the allocated block pointer.
 * @param[in] timeout Must be NXT_NO_WAIT; blocking is unsupported.
 * @retval NXT_KERNEL_NULL_PTR @p pool or @p block is NULL.
 * @return Allocation status.
 * @retval NXT_KERNEL_OK A block was allocated and written to @p block.
 * @retval NXT_KERNEL_MEM_FAIL No free block exists; failure count incremented.
 * @note Public dispatch validates object identity, ownership and output extent.
 */
nxt_api_status_t nxt_mempool_alloc(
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
 * @return Block release status.
 * @retval NXT_KERNEL_OK Block pushed onto the free-list head.
 * @retval NXT_KERNEL_NULL_PTR @p pool or @p block is NULL.
 * @retval NXT_KERNEL_INVALID_PARAM Address is outside the pool or not aligned
 *                                  to a block boundary.
 * @note Duplicate free is rejected by scanning the free list before mutation.
 */
nxt_api_status_t nxt_mempool_free(
    nxt_mempool_t *pool,
    void *block
);

/**
 * @brief Reset a memory pool.
 *
 * Reconstructs the free list and clears counters while preserving registry
 * identity, ownership and sharing grants.
 *
 * @param[in,out] pool Pool to reset.
 *
 * @retval NXT_KERNEL_NULL_PTR @p pool is NULL.
 * @return Pool reset status.
 * @retval NXT_KERNEL_BUSY Blocks remain allocated; the pool is unchanged.
 * @retval NXT_KERNEL_OK Free list and counters were reset in place.
 */
nxt_api_status_t nxt_mempool_reset(
    nxt_mempool_t *pool
);

/**
 * @brief Get runtime statistics.
 *
 * @param[in] pool Pool to query.
 * @param[out] stats Destination for a statistics snapshot.
 *
 * @return Statistics query status.
 * @retval NXT_KERNEL_OK Statistics copied.
 * @retval NXT_KERNEL_NULL_PTR Either pointer is NULL.
 * @note Public dispatch validates identity and copies a serialized snapshot.
 */
nxt_api_status_t nxt_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats
);

/**
 * @brief Read the aligned memory-pool block size.
 * @param[in] pool Registered component control block.
 * @param[out] block_size Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_get_block_size(
    const nxt_mempool_t *pool,
    uint32_t *block_size
);

/**
 * @brief Read the memory-pool block count.
 * @param[in] pool Registered component control block.
 * @param[out] block_count Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_get_block_count(
    const nxt_mempool_t *pool,
    uint32_t *block_count
);

/**
 * @brief Read the number of free memory-pool blocks.
 * @param[in] pool Registered component control block.
 * @param[out] free_blocks Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_get_free_blocks(
    const nxt_mempool_t *pool,
    uint32_t *free_blocks
);

/**
 * @brief Read the number of allocated memory-pool blocks.
 * @param[in] pool Registered component control block.
 * @param[out] used_blocks Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_get_used_blocks(
    const nxt_mempool_t *pool,
    uint32_t *used_blocks
);

/**
 * @brief Check whether no memory-pool blocks are allocated.
 * @param[in] pool Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_is_empty(
    const nxt_mempool_t *pool,
    bool *result
);

/**
 * @brief Check whether every memory-pool block is allocated.
 * @param[in] pool Registered component control block.
 * @param[out] result Destination value, written only on success.
 * @retval NXT_KERNEL_OK Operation completed and the output is valid.
 * @retval NXT_KERNEL_NULL_PTR The required output pointer is NULL.
 * @return Kernel completion or validation status.
 * @note Errors preserve the previous output value.
 */
nxt_api_status_t nxt_mempool_is_full(
    const nxt_mempool_t *pool,
    bool *result
);


/*==============================================================================
 *                              CPU STATISTICS API
 *============================================================================*/

/**
 * @brief Copy a consistent system CPU accounting snapshot.
 * @param[out] stats Destination snapshot, written only on success.
 * @return Kernel completion or validation status.
 */
nxt_api_status_t nxt_get_cpu_stats(
    nxt_system_cpu_stats_t *stats
);


/*==============================================================================
 *                         C++ COMPATIBILITY
 *============================================================================*/

#ifdef __cplusplus
}
#endif


#endif /* NXT_API_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
