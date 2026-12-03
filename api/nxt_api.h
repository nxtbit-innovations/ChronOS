/******************************************************************************
 * @file    nxt_api.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Public user-space API for the NxtCore-SRT kernel.
 *
 * @details
 * This header exposes SVC-backed operating-system lifecycle, scheduler, task,
 * mutex, software-timer, and event-flags services. The included semaphore,
 * queue, mailbox, stream-buffer, and memory-pool headers also expose
 * direct services for trusted firmware; those functions do not use the syscall
 * layer.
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

/* Direct services for trusted firmware. */
#include "nxt_semaphore.h"
#include "nxt_queue.h"
#include "nxt_mailbox.h"
#include "nxt_stream_buffer.h"
#include "nxt_mempool.h"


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
 * @warning The dispatcher currently writes raw nxt_kernel_status_t values into
 *          the request without mapping them to nxt_syscall_status_t. Apart
 *          from the shared zero success value, callers must not assume that a
 *          numeric result identifies the same-named syscall enumerator.
 */
typedef nxt_syscall_status_t nxt_api_status_t;

/** @brief Read the current kernel tick. */
nxt_api_status_t nxt_get_tick(uint32_t *tick);

/** @brief Delete an event group and cancel its pending waits. */
nxt_api_status_t nxt_event_flags_delete(nxt_event_flags_t *event);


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
 * @pre The scheduler must not already be running.
 *
 * @note Call this function once before creating tasks or starting the kernel.
 *       The implementation does not guard against repeated initialization.
 */
void nxt_os_init(void);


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
 * @warning Calling this function when the kernel is not initialized causes a
 *          kernel panic.
 * @warning This function does not return after a successful bootstrap.
 */
void nxt_os_start(void);


/*------------------------------------------------------------------------------
 *                           TEST / DEBUG API
 *----------------------------------------------------------------------------*/

/**
 * @brief Execute the public test entry point.
 *
 * @param[in] a First test value; currently ignored.
 * @param[in] b Second test value; currently ignored.
 *
 * @retval NXT_SYSCALL_OK Always in the current implementation.
 *
 * @warning This function is currently a stub. It does not issue a syscall or
 *          validate the syscall pipeline.
 */
nxt_api_status_t nxt_test(uint32_t a, uint32_t b);


/*------------------------------------------------------------------------------
 *                         SCHEDULER CONTROL API
 *----------------------------------------------------------------------------*/

/**
 * @brief Request that the calling task yield the processor.
 *
 * @details
 * Issues the yield syscall through SVC. The current kernel-side yield handler
 * does not perform scheduler selection, so this API does not presently
 * guarantee that another ready task will run.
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
nxt_api_status_t nxt_delay(uint32_t ms);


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
 * @param[in] entry Task entry function. The function must not return.
 * @param[in] arg Argument passed to @p entry in register R0 when the task first
 *                runs. The pointed-to data remains owned by the caller.
 * @param[in] name Optional null-terminated task name. The kernel copies at
 *                 most NXT_OBJECT_NAME_MAX_LEN - 1 bytes when non-NULL.
 * @param[in,out] stack Pointer to the caller-owned task stack buffer.
 * @param[in] stack_size_words Stack capacity in 32-bit words; must be at least
 *                             the kernel minimum of 16 words.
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
    uint8_t  *name,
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
nxt_api_status_t nxt_task_delete(void *tcb);


/**
 * @brief Suspend a task.
 *
 * @details
 * A READY or RUNNING task is removed from its ready queue. A BLOCKED task is
 * removed from delay tracking. The target is then placed in the suspended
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
nxt_api_status_t nxt_task_suspend(void *tcb);


/**
 * @brief Resume a suspended task.
 *
 * @details
 * Moves a suspended task to the tail of its priority ready queue. If the
 * resumed task has a higher priority than the current task, the scheduler is
 * invoked immediately. A valid task that is not suspended is left unchanged.
 *
 * @param[in,out] tcb Pointer to a valid task control block accessible to the
 *                    caller.
 *
 * @retval NXT_SYSCALL_OK The request passed validation. This also applies when
 *                        the target was not in the suspended state.
 * @return A nonzero status if the object or caller permissions are invalid.
 *
 * @pre The target must be a registered task object.
 */
nxt_api_status_t nxt_task_resume(void *tcb);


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
 * @warning Current syscall validation requires @p mutex to already contain a
 *          valid mutex object header before the create handler is entered.
 */
nxt_api_status_t nxt_mutex_create(void *mutex);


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
nxt_api_status_t nxt_mutex_lock(void *mutex, uint32_t timeout);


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
nxt_api_status_t nxt_mutex_unlock(void *mutex);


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
nxt_api_status_t nxt_timer_delete(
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
 * @warning The wrapper dereferences @p state unconditionally; passing NULL is
 *          invalid.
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
 * @warning The wrapper dereferences @p remaining unconditionally; passing NULL
 *          is invalid.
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
 * @warning The control block must remain valid for the life of the object. No
 *          public event-flags deletion service is exposed by this API.
 * @warning Current syscall validation requires @p event to already contain a
 *          valid event-flags object header before the create handler is
 *          entered.
 */
nxt_api_status_t nxt_event_flags_create(
        nxt_event_flags_t *event);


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
 */
nxt_api_status_t nxt_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags);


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
        nxt_event_flags_bits_t flags);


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
 *                    timeout expiration. A zero timeout is armed at the current
 *                    tick and is processed by timeout handling after blocking.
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
        uint32_t timeout);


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
        nxt_event_flags_bits_t *flags);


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
