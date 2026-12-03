/******************************************************************************
 * @file    nxt_api.c
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   NxtCore-SRT user-space RTOS API implementation.
 *
 * @details
 * This file implements the public user-space API for NxtCore-SRT. It provides
 * the user entry points for operating-system lifecycle, scheduler, task,
 * mutex, timer, and event-flags services.
 *
 * The implementation is intentionally thin:
 * - Lifecycle functions call the kernel bootstrap routines directly.
 * - Implemented services forward requests to the syscall abstraction layer.
 * - nxt_timer_create() assembles its five arguments into the syscall ABI's
 *   timer-creation parameter block.
 * - nxt_test() is a current no-op stub.
 *
 * @note Status-returning wrappers preserve the status produced by the syscall
 *       layer; they do not translate kernel status values.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

/*==============================================================================
 *                          PUBLIC FUNCTIONS
 *============================================================================*/

/* Kernel lifecycle initialization is performed directly, before user-task
 * syscall context exists. */
NXT_SECTION_USER_API
void nxt_os_init(void)
{
    nxt_kernel_init();
}

/* Scheduler startup enters the kernel directly and performs its own bootstrap
 * SVC after validating the lifecycle state. */
NXT_SECTION_USER_API
void nxt_os_start(void)
{
    nxt_kernel_start();
}


/* Reserved test entry point; no syscall is issued by the current stub. */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_test(uint32_t a, uint32_t b)
{
    return 0;
}


/* Forward the request without translating the syscall result. */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_yield(void)
{
    return nxt_syscall_yield();
}


/* The value named ms is forwarded unchanged; the kernel treats it as ticks. */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_delay(uint32_t ms)
{
    return nxt_syscall_delay(ms);
}


/* The syscall layer builds the task-creation ABI block and assigns the public
 * user privilege and permission set. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
){
    return nxt_syscall_task_create(
        tcb,
        entry,
        arg,
        name,
        stack,
        stack_size_words,
        priority
    );
}


/* Request deletion of the supplied task through the syscall layer. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_delete(void *tcb)
{
    return nxt_syscall_task_delete(tcb);
}


/* Task-state validation and scheduler interaction occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_suspend(void *tcb)
{
    return nxt_syscall_task_suspend(tcb);
}


/* Task-state validation and any preemption decision occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_resume(void *tcb)
{
    return nxt_syscall_task_resume(tcb);
}

/* Mutex initialization and object registration occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_create(void *mutex){
    return nxt_syscall_mutex_create(mutex);
}

/* Blocking, timeout setup, and recursive ownership are handled by the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_lock(void *mutex, uint32_t timeout) {
    return nxt_syscall_mutex_lock(mutex, timeout);
}

/* Ownership validation and waiter handoff are handled by the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_unlock(void *mutex) {
    return nxt_syscall_mutex_unlock(mutex);
}

/* Timer creation uses a parameter block because the request ABI exposes four
 * scalar argument slots. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_create(
        nxt_timer_t             *timer,
        nxt_timer_mode_t         mode,
        uint32_t                 period_tick,
        nxt_timer_callback_t     callback,
        void                    *argument)
{

    /* The syscall ABI carries the creation arguments through one parameter
     * block that remains valid for the duration of the synchronous SVC. */
    nxt_timer_create_params_t params;

    params.timer       = timer;
    params.mode        = mode;
    params.period_tick = period_tick;
    params.callback    = callback;
    params.argument    = argument;

    return nxt_syscall_timer_create(&params);
}

/* Timer deletion is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_delete(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_delete(timer);
}

/* Timer start is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_start(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_start(timer);
}

/* Timer stop is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_stop(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_stop(timer);
}

/* Timer restart is delegated to the syscall layer without local mutation. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_restart(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_restart(timer);
}

/* Period validation and a possible active-timer restart occur in the kernel. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_change_period(
        nxt_timer_t *timer,
        uint32_t period_tick)
{
    return nxt_syscall_timer_change_period(
                timer,
                period_tick);
}

/* The syscall wrapper copies the returned value through state. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_state(
        nxt_timer_t *timer,
        nxt_timer_state_t *state)
{
    return nxt_syscall_timer_get_state(
                timer,
                state);
}

/* The syscall wrapper copies the returned tick count through remaining. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_remaining(
        nxt_timer_t *timer,
        uint32_t *remaining)
{
    return nxt_syscall_timer_get_remaining(
                timer,
                remaining);
}

/* Event object initialization and registration occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_create(
        nxt_event_flags_t *event)
{
    return nxt_syscall_event_flags_create(
                event);
}


/* Waiter evaluation, wakeup, and scheduling occur in kernel context. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    return nxt_syscall_event_flags_set(
                event,
                flags);
}


/* The kernel performs the read-modify-write inside its critical section. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_clear(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    return nxt_syscall_event_flags_clear(
                event,
                flags);
}


/* The kernel owns condition evaluation, blocking, timeout, and wakeup. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_wait(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags,
        uint32_t option,
        uint32_t timeout)
{
    return nxt_syscall_event_flags_wait(
                event,
                flags,
                option,
                timeout);
}


/* The syscall wrapper copies the returned snapshot when flags is non-NULL. */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_get(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t *flags)
{
    return nxt_syscall_event_flags_get(
                event,
                flags);
}


NXT_SECTION_USER_API
nxt_api_status_t nxt_get_tick(uint32_t *tick)
{
    return nxt_syscall_get_tick(tick);
}

NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_delete(nxt_event_flags_t *event)
{
    return nxt_syscall_event_flags_delete(event);
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
