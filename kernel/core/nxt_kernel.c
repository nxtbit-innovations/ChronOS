/******************************************************************************
 * @file    nxt_kernel.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements kernel lifecycle, tick handling, and syscall operations.
 *
 * @details
 * Coordinates subsystem initialization and bootstrap, translates validated
 * syscall request slots into task, mutex, timer, and event-flags operations,
 * emits trace records, maintains kernel state and time, and supplies nested
 * interrupt-masking critical sections for Cortex-M.
 *
 * @note
 * Blocking mutex and event-flag operations retain the request pointer in the
 * current TCB so wakeup processing can complete the syscall later.
 *
 * @warning
 * These entry points expect privileged, dispatcher-validated requests. Some
 * handlers perform only partial validation, and the critical-section nesting
 * counter is global rather than per-core.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_kernel.h"
#include "nxt_panic.h"
#include "nxt_scheduler.h"
#include "nxt_port.h"
#include "nxt_api.h"
#include "stm32f401xe.h"
#include "nxt_task.h"
#include "nxt_idle_task.h"
#include "nxt_cpu_stats.h"
#include "nxt_api_section.h"
#include "nxt_mutex.h"
#include "nxt_timeout.h"
#include "nxt_timer.h"
#include "nxt_trace.h"
#include "nxt_event_flags.h"
#include "nxt_scheduler_policy.h"

/* =========================================================
 * INTERNAL KERNEL STATE
 * ========================================================= */

/** @brief Global nesting depth for interrupt-masking critical sections. */
static volatile uint32_t critical_nesting = 0;

/** @brief Wrapping tick count incremented by nxt_kernel_tick(). */
static volatile uint32_t nxt_tick = 0;

/** @brief Current kernel lifecycle state. */
static nxt_kernel_state_t g_nxt_kernel_state = NXT_KERNEL_STOPPED;

/* =========================================================
 * INTERNAL FUNCTIONS
 * ========================================================= */
/**
 * @brief Evaluates task-creation privilege against the kernel lifecycle.
 * @param[in] params Task creation parameters to validate.
 * @retval true Creation is permitted during bootstrap, for a user task with
 *              user-only capabilities during runtime, or for a kernel task
 *              created by a kernel task.
 * @retval false Parameters are NULL, lifecycle is unsuitable, or privilege
 *               rules are not satisfied.
 */
static bool nxt_kernel_validate_task_create(
        const nxt_task_create_params_t *params)
{

    if(params == NULL) {
        return false;
    }

    if ((params->privilege != NXT_PRIV_USER &&
         params->privilege != NXT_PRIV_KERNEL) ||
        (params->permission & ~NXT_PERM_ALL) != 0U) {
        return false;
    }

    /* Bootstrap phase */
    if(g_nxt_kernel_state == NXT_KERNEL_INITIALIZED) { 
        return true;
    }

    /* Normal runtime */
    if(g_nxt_kernel_state == NXT_KERNEL_RUNNING)
    {
        /* User tasks may grant only capabilities available to user tasks. */
        if(params->privilege == NXT_PRIV_USER){
            return (params->permission & ~NXT_PERM_USER_TASK) == 0U;
        }

        /* Creating kernel tasks: Only kernel task can create them. */
        if(params->privilege == NXT_PRIV_KERNEL) {
            nxt_tcb_t *current_tcb = nxt_scheduler_get_current();

            if(current_tcb == NULL) {
                return false;
            }

            if(current_tcb->obj_header.privilege != NXT_PRIV_KERNEL) {
                return false;
            }

            return true;
        }
    }

    return false;
}

/* =========================================================
 * KERNEL INIT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Initialize kernel subsystems in dependency order, then create the idle task. */
void nxt_kernel_init(void)
{
    nxt_object_system_init();
    nxt_scheduler_init();
    nxt_timeout_init();
    nxt_cpu_stats_init();
    nxt_port_init();   // PendSV priority setup, etc.
    
#if CONFIG_NXT_TRACE_ENABLE
    nxt_trace_init();
#endif

    NXTRACE_EVENT_SIMPLE(NXT_TRACE_EVENT_KERNEL_INIT);
    
    g_nxt_kernel_state = NXT_KERNEL_INITIALIZED;
}

/* =========================================================
 * START KERNEL (FIRST TASK LAUNCH)
 * ========================================================= */
NXT_SECTION_KERNEL
/* Transition through STARTED and enter the non-returning bootstrap syscall. */
void nxt_kernel_start(void)
{
    /* Check current kernel state */
    if (g_nxt_kernel_state != NXT_KERNEL_INITIALIZED){
        NXT_KERNEL_PANIC(NXT_PANIC_OS_INIT, "");
    }
    
    /* Update kernel state */
    g_nxt_kernel_state = NXT_KERNEL_STARTED;

#if CONFIG_NXT_TRACE_ENABLE
    nxt_trace_enable();
#endif

    NXTRACE_EVENT_SIMPLE(NXT_TRACE_EVENT_KERNEL_START);

    /* start first task: This function should not return */
    nxt_syscall_start_bootstrap();

    /* Safety: should never execute */
    NXT_KERNEL_PANIC(
        NXT_PANIC_SCHEDULER_ERROR,
        "");
}


/* =========================================================
 * TASK MANAGEMENT
 * ========================================================= */
/* =========================================================
 * TASK CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Decode creation parameters, delegate allocation/setup, and trace success. */
nxt_kernel_status_t nxt_kernel_task_create(nxt_syscall_req_t *req)
{
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    nxt_task_create_params_t *params =
        (nxt_task_create_params_t *)req->args.a;

    if (params == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (params->entry == NULL || 
        params->stack == NULL ||
        params->tcb   == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (!nxt_kernel_validate_task_create(params)) {
        return NXT_KERNEL_PERMISSION_DENIED;
    }

    nxt_tcb_t *tcb = (nxt_tcb_t *)params->tcb;

    status =  __nxt_internal_task_create(
        params->tcb,
        params->entry,
        params->arg,
        params->name,
        params->stack,
        params->stack_size_words,
        params->priority,
        params->privilege,
        params->permission
    );

    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TASK_CREATE, &(tcb->obj_header));
    return status;
}

/* =========================================================
 * TASK DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Remove the validated task from scheduling and destroy its object entry. */
nxt_kernel_status_t nxt_kernel_task_delete(nxt_syscall_req_t *req){
    nxt_tcb_t *tcb;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    tcb = (nxt_tcb_t *)req->args.a;
    if (tcb == NULL)
        return NXT_KERNEL_NULL_PTR;

    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    if (tcb == nxt_idle_task_get_tcb() ||
        tcb->state == NXT_TASK_BLOCKED || tcb->state == NXT_TASK_DELETED ||
        tcb->mutexes_held != 0U)
        return NXT_KERNEL_TASK_INVALID_STATE;

    nxt_scheduler_delete_task(tcb);

    return nxt_object_destroy(&tcb->obj_header);
}

/* =========================================================
 * TASK SUSPEND
 * ========================================================= */
NXT_SECTION_KERNEL
/* Validate the supplied TCB header before removing it from scheduling. */
nxt_kernel_status_t nxt_kernel_task_suspend(nxt_syscall_req_t *req){
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_tcb_t *tcb = (nxt_tcb_t *)req->args.a;
    if (tcb == NULL)
        return NXT_KERNEL_NULL_PTR;


    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    if (tcb == nxt_idle_task_get_tcb())
        return NXT_KERNEL_TASK_INVALID_STATE;

    status = nxt_scheduler_suspend_task(tcb);
    if (status != NXT_KERNEL_OK)
        return status;

    NXTRACE_EVENT_OBJECT(NXT_TRACE_EVENT_TASK_SUSPEND, &(tcb->obj_header));

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK RESUME
 * ========================================================= */
NXT_SECTION_KERNEL
/* Validate the supplied TCB header before returning it to scheduling. */
nxt_kernel_status_t nxt_kernel_task_resume(nxt_syscall_req_t *req){
    nxt_kernel_status_t status;
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    nxt_tcb_t *tcb = (nxt_tcb_t *)req->args.a;
    if (tcb == NULL)
        return NXT_KERNEL_NULL_PTR;


    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    status = nxt_scheduler_resume_task(tcb);
    if (status != NXT_KERNEL_OK)
        return status;

    NXTRACE_EVENT_OBJECT(NXT_TRACE_EVENT_TASK_RESUME, &(tcb->obj_header));

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK YIELD
 * ========================================================= */
NXT_SECTION_KERNEL
/* Preserve diagnostic CPU-register reads and signal syscall blocking. */
nxt_kernel_status_t nxt_kernel_task_yield(nxt_syscall_req_t *req){
    (void)req;

    if (nxt_scheduler_get_current() == NULL)
        return NXT_KERNEL_INVALID_CONTEXT;

    nxt_scheduler_rotate_current_priority();
    nxt_scheduler_schedule();

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TASK DELAY
 * ========================================================= */
NXT_SECTION_KERNEL
/* Convert the relative delay to an absolute wake tick and block the caller. */
nxt_kernel_status_t nxt_kernel_task_delay(nxt_syscall_req_t *req){
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    uint32_t ticks = req->args.a;

    if (ticks == 0)
        return NXT_KERNEL_OK;

    if (ticks > INT32_MAX) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    uint32_t wake_time = nxt_tick + ticks;

    nxt_tcb_t *tcb = nxt_scheduler_get_current();

    nxt_scheduler_delay_current_task(wake_time);
    NXTRACE_EVENT(NXT_TRACE_EVENT_TASK_BLOCK, &(tcb->obj_header), wake_time, 0);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * MUTEX CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Decode a mutex pointer and delegate object initialization. */
nxt_kernel_status_t nxt_kernel_mutex_create(nxt_syscall_req_t *req) {
    nxt_mutex_t *mutex;

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    mutex = (nxt_mutex_t *)req->args.a;

    if (mutex == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    NXTRACE_EVENT_OBJECT(NXT_TRACE_EVENT_MUTEX_CREATE, &(mutex->obj_header));

    return __nxt_internal_mutex_init(mutex);
}

/* =========================================================
 * MUTEX LOCK
 * ========================================================= */
NXT_SECTION_KERNEL
/* Associate the request with the current task before a possibly blocking lock. */
nxt_kernel_status_t nxt_kernel_mutex_lock(nxt_syscall_req_t *req) {
    nxt_mutex_t *mutex;
    uint32_t     timeout;
    nxt_tcb_t   *current;
    nxt_kernel_status_t status;

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    mutex = (nxt_mutex_t *)req->args.a;
    timeout = req->args.b;

    if (mutex == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    current = nxt_scheduler_get_current();

    if (current == NULL)
        return NXT_KERNEL_INVALID_CONTEXT;

    /*
     * Associate this syscall with the task.
     * Only needed if the syscall blocks.
     */
    current->pending_syscall = req;

    status = __nxt_internal_mutex_lock(mutex, timeout);
    if (status != NXT_KERNEL_SYSBLOCK) {
        current->pending_syscall = NULL;
    }

    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_MUTEX_LOCK, &(mutex->obj_header));

    return status;
}

/* =========================================================
 * MUTEX UNLOCK
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate ownership release and trace only a successful unlock. */
nxt_kernel_status_t nxt_kernel_mutex_unlock(nxt_syscall_req_t *req) {
    nxt_mutex_t *mutex;
    nxt_kernel_status_t status;

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    mutex = (nxt_mutex_t *)req->args.a;

    if (mutex == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    status = __nxt_internal_mutex_unlock(mutex);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_MUTEX_UNLOCK, &(mutex->obj_header));

    return status;
}

/* =========================================================
 * TIMER CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Decode timer creation parameters and trace successful initialization. */
nxt_kernel_status_t nxt_kernel_timer_create(nxt_syscall_req_t *req) {
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    nxt_timer_create_params_t *params =
        (nxt_timer_create_params_t *)req->args.a;

    if (params == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (params->timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_create(
        params->timer,
        params->mode,
        params->period_tick,
        params->callback,
        params->argument
    );

    nxt_timer_t *timer = params->timer;
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_CREATE, &(timer->obj_header));

    return status;
}

/* =========================================================
 * TIMER DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer deletion and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_delete(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_delete(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_DELETE, &(timer->obj_header));

    return status;
}

/* =========================================================
 * TIMER START
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer start and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_start(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;
    
    status=  __nxt_internal_timer_start(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_START, &(timer->obj_header));

    return status;
}

/* =========================================================
 * TIMER RE-START
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer restart and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_restart(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_restart(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_RESTART, &(timer->obj_header));

    return status;
}

/* =========================================================
 * TIMER STOP
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer stop and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_stop(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_stop(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_STOP, &(timer->obj_header));

    return status;
}

/* =========================================================
 * TIMER CHANGE PERIOD
 * ========================================================= */
NXT_SECTION_KERNEL
/* Forward the requested period without applying wrapper-level range checks. */
nxt_kernel_status_t nxt_kernel_timer_change_period(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;
    uint32_t period;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer  = (nxt_timer_t *)req->args.a;
    period = req->args.b;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    return __nxt_internal_timer_change_period(
                timer,
                period);
}

/* =========================================================
 * TIMER GET STATUS
 * ========================================================= */
NXT_SECTION_KERNEL
/* Copy the internal timer state directly into the syscall value field. */
nxt_kernel_status_t nxt_kernel_timer_get_status(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = __nxt_internal_timer_get_state(timer);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * TIMER GET REMAINING
 * ========================================================= */
NXT_SECTION_KERNEL
/* Copy the internal remaining-tick value into the syscall value field. */
nxt_kernel_status_t nxt_kernel_timer_get_remaining(nxt_syscall_req_t *req) {
    nxt_timer_t *timer;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer     = (nxt_timer_t *)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = __nxt_internal_timer_get_remaining(timer);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * EVENT FLAGS CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate event-object initialization and trace successful creation. */
nxt_kernel_status_t nxt_kernel_event_flags_create(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_init(event);

    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_EVENT_FLAGS_CREATE,
        &(event->obj_header));

    return status;
}


/* =========================================================
 * EVENT FLAGS DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate event-object deletion and trace successful destruction. */
nxt_kernel_status_t nxt_kernel_event_flags_delete(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_delete(event);

    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_EVENT_FLAGS_DELETE,
        &(event->obj_header));

    return status;
}


/* =========================================================
 * EVENT FLAGS SET
 * ========================================================= */
NXT_SECTION_KERNEL
/* Apply a bit mask and trace successful flag publication. */
nxt_kernel_status_t nxt_kernel_event_flags_set(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;
    flags = (nxt_event_flags_bits_t)req->args.b;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_set(
                event,
                flags);

    if (status == NXT_KERNEL_OK) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_EVENT_FLAGS_SET,
            &(event->obj_header),
            flags,
            event->flags);
    }

    return status;
}


/* =========================================================
 * EVENT FLAGS CLEAR
 * ========================================================= */
NXT_SECTION_KERNEL
/* Clear a bit mask and trace successful modification. */
nxt_kernel_status_t nxt_kernel_event_flags_clear(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;
    flags = (nxt_event_flags_bits_t)req->args.b;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_clear(
                event,
                flags);

    if (status == NXT_KERNEL_OK) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_EVENT_FLAGS_CLEAR,
            &(event->obj_header),
            flags,
            event->flags);
    }

    return status;
}


/* =========================================================
 * EVENT FLAGS WAIT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Retain the request in the current TCB before a possibly blocking wait. */
nxt_kernel_status_t nxt_kernel_event_flags_wait(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    uint32_t option;
    uint32_t timeout;
    nxt_kernel_status_t status;
    nxt_tcb_t   *current;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    current = nxt_scheduler_get_current();
    if (current == NULL)
        return NXT_KERNEL_INVALID_CONTEXT;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event   = (nxt_event_flags_t *)req->args.a;
    flags   = (nxt_event_flags_bits_t)req->args.b;
    option  = req->args.c;
    timeout = req->args.d;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    current->pending_syscall = req;

    status = __nxt_internal_event_flags_wait(
                event,
                flags,
                option,
                timeout);

    if (status != NXT_KERNEL_SYSBLOCK) {
        current->pending_syscall = NULL;
    }

    if (status == NXT_KERNEL_OK) {
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_EVENT_FLAGS_WAIT,
            &(event->obj_header),
            flags,
            current->wait_value);
    }

    return status;
}


/* =========================================================
 * EVENT FLAGS GET
 * ========================================================= */
NXT_SECTION_KERNEL
/* Query through the subsystem API and publish bits only after success. */
nxt_kernel_status_t nxt_kernel_event_flags_get(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_get(
                event,
                &flags);

    if (status == NXT_KERNEL_OK) {
        req->value = flags;
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_EVENT_FLAGS_GET,
            &(event->obj_header),
            flags,
            0U);
    }

    return status;
}


/* =========================================================
 * EVENT FLAGS GET STATUS
 * ========================================================= */
NXT_SECTION_KERNEL
/* Expose the object's flags field directly without subsystem validation. */
nxt_kernel_status_t nxt_kernel_event_flags_get_status(nxt_syscall_req_t *req)
{
    nxt_event_flags_t *event;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = event->flags;

    return NXT_KERNEL_OK;
}

/* =========================================================
 * DEFAULT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Reject syscall-table entries that have no implemented operation. */
nxt_kernel_status_t nxt_kernel_default(nxt_syscall_req_t *req){
    return NXT_KERNEL_UNSUPPORTED;
}

/* =========================================================
 * SYSTEM TICK
 * ========================================================= */
NXT_SECTION_KERNEL
/* Update every tick-driven subsystem while interrupts remain masked. */
void nxt_kernel_tick(void)
{
    uint32_t state = nxt_kernel_enter_critical();

#if CONFIG_NXT_TRACE_TICK_ENABLE
    uint32_t timestamp = nxt_port_get_timestamp();
#endif

    nxt_tick++;
    nxt_scheduler_policy_tick();
    nxt_scheduler_update_delays(nxt_tick);
    nxt_scheduler_update_time_slice();
    nxt_timeout_tick();

#if CONFIG_NXT_TRACE_TICK_ENABLE
    if (nxt_tick % CONFIG_NXT_TRACE_TICK_PERIOD == 0){
        NXTRACE_EVENT(
            NXT_TRACE_EVENT_TICK, 
            NULL, 
            nxt_tick,
            nxt_port_get_timestamp() - timestamp);
    }
#endif

    nxt_kernel_exit_critical(state);
}

/* =========================================================
 * CRITICAL SECTION
 * ========================================================= */
/* =========================================================
 * CRITICAL SECTION ENTER
 * ========================================================= */
NXT_SECTION_KERNEL
/* Save PRIMASK, disable interrupts, and increment the global nesting depth. */
uint32_t nxt_kernel_enter_critical(void)
{
    uint32_t primask;

    __asm volatile ("mrs %0, primask" : "=r"(primask));
    __asm volatile ("cpsid i" ::: "memory");

    critical_nesting++;
    return primask;
}

/* =========================================================
 * CRITICAL SECTION EXIT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Restore the caller's PRIMASK only when the outermost nesting level exits. */
void nxt_kernel_exit_critical(uint32_t state)
{
    if (--critical_nesting == 0)
    {
        __asm volatile ("msr primask, %0" :: "r"(state) : "memory");
    }
}

/* =========================================================
 * KERNEL STATE CONTROL
 * ========================================================= */
/* =========================================================
 * KERNEL SET RUNNING
 * ========================================================= */
NXT_SECTION_KERNEL
/* Mark the lifecycle as RUNNING after bootstrap syscall handling begins. */
void nxt_kernel_set_running(void){
    g_nxt_kernel_state = NXT_KERNEL_RUNNING;
}   

/* =========================================================
 * KERNEL IS RUNNING
 * ========================================================= */
NXT_SECTION_KERNEL
/* Return the current lifecycle state without additional synchronization. */
nxt_kernel_state_t nxt_kernel_get_state(void)
{
    return g_nxt_kernel_state;
}

NXT_SECTION_KERNEL
/* Return the current wrapping tick without entering a critical section. */
nxt_kernel_status_t nxt_kernel_read_tick(nxt_syscall_req_t *req)
{
    req->value = nxt_kernel_get_tick();
    return NXT_KERNEL_OK;
}

NXT_SECTION_KERNEL
uint32_t nxt_kernel_get_tick(void){
    return nxt_tick;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
