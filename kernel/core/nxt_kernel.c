/******************************************************************************
 * @file    nxt_kernel.c
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Implements kernel lifecycle, tick handling, and syscall operations.
 *
 * @details
 * Coordinates subsystem initialization and bootstrap, translates validated
 * syscall request slots into task, synchronization, timer, IPC and memory operations,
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
#include "nxt_semaphore.h"
#include "nxt_queue.h"
#include "nxt_mailbox.h"
#include "nxt_stream_buffer.h"
#include "nxt_mempool.h"
#include "nxt_syscall_priv.h"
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
        NXT_KERNEL_PANIC(NXT_PANIC_OS_INIT, "Kernel start requires initialized state");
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
        (nxt_task_create_params_t *)(uintptr_t)req->args.a;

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

    return status;
}

/* =========================================================
 * TASK DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Remove the validated task from scheduling and destroy its object entry. */
nxt_kernel_status_t nxt_kernel_task_destroy(nxt_syscall_req_t *req){
    nxt_tcb_t *tcb;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    tcb = (nxt_tcb_t *)(uintptr_t)req->args.a;
    if (tcb == NULL)
        return NXT_KERNEL_NULL_PTR;

    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    if (tcb == nxt_idle_task_get_tcb() ||
        tcb->state == NXT_TASK_BLOCKED || tcb->state == NXT_TASK_DELETED ||
        tcb->mutexes_held != 0U)
        return NXT_KERNEL_TASK_INVALID_STATE;

    nxt_object_revoke_owner(tcb);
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

    nxt_tcb_t *tcb = (nxt_tcb_t *)(uintptr_t)req->args.a;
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

    nxt_tcb_t *tcb = (nxt_tcb_t *)(uintptr_t)req->args.a;
    if (tcb == NULL)
        return NXT_KERNEL_NULL_PTR;


    status = nxt_object_is_valid(&tcb->obj_header, NXT_OBJECT_TASK);
    if (status != NXT_KERNEL_OK)
        return status;

    status = nxt_scheduler_resume_task(tcb);
    if (status != NXT_KERNEL_OK)
        return status;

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

    nxt_scheduler_delay_current_task(wake_time);

    return NXT_KERNEL_OK;
}

/* =========================================================
 * MUTEX CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Decode a mutex pointer and delegate object initialization. */
nxt_kernel_status_t nxt_kernel_mutex_create(nxt_syscall_req_t *req) {
#if CONFIG_NXT_MUTEX_ENABLE
    nxt_mutex_t *mutex;
    nxt_kernel_status_t status;

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    mutex = (nxt_mutex_t *)(uintptr_t)req->args.a;

    if (mutex == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    status = __nxt_internal_mutex_init(mutex);
    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_MUTEX_CREATE,
        &mutex->obj_header);

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * MUTEX LOCK
 * ========================================================= */
NXT_SECTION_KERNEL
/* Associate the request with the current task before a possibly blocking lock. */
nxt_kernel_status_t nxt_kernel_mutex_lock(nxt_syscall_req_t *req) {
#if CONFIG_NXT_MUTEX_ENABLE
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

    mutex = (nxt_mutex_t *)(uintptr_t)req->args.a;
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

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * MUTEX UNLOCK
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate ownership release to the mutex subsystem. */
nxt_kernel_status_t nxt_kernel_mutex_unlock(nxt_syscall_req_t *req) {
#if CONFIG_NXT_MUTEX_ENABLE
    nxt_mutex_t *mutex;
    nxt_kernel_status_t status;

    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    mutex = (nxt_mutex_t *)(uintptr_t)req->args.a;

    if (mutex == NULL) {
        return NXT_KERNEL_INVALID_PARAM;
    }

    status = __nxt_internal_mutex_unlock(mutex);

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Decode timer creation parameters and trace successful initialization. */
nxt_kernel_status_t nxt_kernel_timer_create(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    nxt_timer_create_params_t *params =
        (nxt_timer_create_params_t *)(uintptr_t)req->args.a;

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

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer deletion and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_destroy(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_delete(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_DELETE, &(timer->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER START
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer start and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_start(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status=  __nxt_internal_timer_start(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_START, &(timer->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER RE-START
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer restart and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_restart(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_restart(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_RESTART, &(timer->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER STOP
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate timer stop and trace only successful completion. */
nxt_kernel_status_t nxt_kernel_timer_stop(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_timer_stop(timer);
    NXTRACE_OBJECT_SUCCESS(status, NXT_TRACE_EVENT_TIMER_STOP, &(timer->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER CHANGE PERIOD
 * ========================================================= */
NXT_SECTION_KERNEL
/* Forward the requested period without applying wrapper-level range checks. */
nxt_kernel_status_t nxt_kernel_timer_change_period(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;
    uint32_t period;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer  = (nxt_timer_t *)(uintptr_t)req->args.a;
    period = req->args.b;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    return __nxt_internal_timer_change_period(
                timer,
                period);

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER GET STATUS
 * ========================================================= */
NXT_SECTION_KERNEL
/* Copy the internal timer state directly into the syscall value field. */
nxt_kernel_status_t nxt_kernel_timer_get_status(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = __nxt_internal_timer_get_state(timer);

    return NXT_KERNEL_OK;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * TIMER GET REMAINING
 * ========================================================= */
NXT_SECTION_KERNEL
/* Copy the internal remaining-tick value into the syscall value field. */
nxt_kernel_status_t nxt_kernel_timer_get_remaining(nxt_syscall_req_t *req) {
#if CONFIG_NXT_TIMER_ENABLE
    nxt_timer_t *timer;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    timer     = (nxt_timer_t *)(uintptr_t)req->args.a;

    if (timer == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = __nxt_internal_timer_get_remaining(timer);

    return NXT_KERNEL_OK;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * EVENT FLAGS CREATE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate event-object initialization and trace successful creation. */
nxt_kernel_status_t nxt_kernel_event_flags_create(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_init(event);

    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_EVENT_FLAGS_CREATE,
        &(event->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS DELETE
 * ========================================================= */
NXT_SECTION_KERNEL
/* Delegate event-object deletion and trace successful destruction. */
nxt_kernel_status_t nxt_kernel_event_flags_destroy(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    status = __nxt_internal_event_flags_delete(event);

    NXTRACE_OBJECT_SUCCESS(
        status,
        NXT_TRACE_EVENT_EVENT_FLAGS_DELETE,
        &(event->obj_header));

    return status;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS SET
 * ========================================================= */
NXT_SECTION_KERNEL
/* Apply a bit mask and trace successful flag publication. */
nxt_kernel_status_t nxt_kernel_event_flags_set(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;
    flags = (nxt_event_flags_bits_t)req->args.b;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (nxt_port_is_kernel_callable_isr()) {
        if ((uintptr_t)event % _Alignof(nxt_event_flags_t) != 0U ||
            sizeof(*event) > UINTPTR_MAX - (uintptr_t)event ||
            !nxt_port_memory_is_valid(event, sizeof(*event), true)) {
            return NXT_KERNEL_INVALID_PTR;
        }

        if (!nxt_object_is_registered((const nxt_object_header_t *)event) ||
            nxt_object_is_valid(&event->obj_header, NXT_OBJECT_EVENT_FLAGS) !=
                NXT_KERNEL_OK) {
            return NXT_KERNEL_BAD_OBJECT;
        }

        if (event->wait_list.size > NXT_EVENT_FLAGS_ISR_MAX_WAITERS) {
            return NXT_KERNEL_UNSUPPORTED_OP;
        }
    }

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

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS CLEAR
 * ========================================================= */
NXT_SECTION_KERNEL
/* Clear a bit mask and trace successful modification. */
nxt_kernel_status_t nxt_kernel_event_flags_clear(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;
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

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS WAIT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Retain the request in the current TCB before a possibly blocking wait. */
nxt_kernel_status_t nxt_kernel_event_flags_wait(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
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

    event   = (nxt_event_flags_t *)(uintptr_t)req->args.a;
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

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS GET
 * ========================================================= */
NXT_SECTION_KERNEL
/* Query through the subsystem API and publish bits only after success. */
nxt_kernel_status_t nxt_kernel_event_flags_get(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;
    nxt_event_flags_bits_t flags;
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;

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

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/* =========================================================
 * EVENT FLAGS GET STATUS
 * ========================================================= */
NXT_SECTION_KERNEL
/* Expose the object's flags field directly without subsystem validation. */
nxt_kernel_status_t nxt_kernel_event_flags_get_status(nxt_syscall_req_t *req)
{
#if CONFIG_NXT_EVENT_FLAGS_ENABLE
    nxt_event_flags_t *event;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    if (req->magic != NXT_SYSCALL_MAGIC)
        return NXT_KERNEL_DENIED;

    event = (nxt_event_flags_t *)(uintptr_t)req->args.a;

    if (event == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    req->value = event->flags;

    return NXT_KERNEL_OK;

#else
    (void)req;
    return NXT_KERNEL_UNSUPPORTED;
#endif
}

/* =========================================================
 * DEFAULT
 * ========================================================= */
NXT_SECTION_KERNEL
/* Reject syscall-table entries that have no implemented operation. */
nxt_kernel_status_t nxt_kernel_default(nxt_syscall_req_t *req){
    return req != NULL && req->id == NXT_SYSCALL_TEST
        ? NXT_KERNEL_OK : NXT_KERNEL_UNSUPPORTED;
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

    nxt_cpu_stats_idle_tick();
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

    primask = nxt_port_enter_critical();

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
        nxt_port_exit_critical(state);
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
 *                          PRIVATE VALIDATION HELPERS
 *============================================================================*/

/**
 * @brief Validate a complete buffer extent against the platform memory map.
 * @param[in] address Start of the requested region.
 * @param[in] size Nonzero region size in bytes.
 * @param[in] write Whether writable access is required.
 * @return true when the complete region is allowed and does not wrap.
 */
static bool nxt_component_range(
    const void *address,
    uint32_t size,
    bool write
)
{
    return address != NULL && size != 0U &&
        size <= UINTPTR_MAX - (uintptr_t)address &&
        nxt_port_memory_is_valid(address, size, write);
}

/**
 * @brief Check that two previously validated memory extents do not overlap.
 * @param[in] a First region start.
 * @param[in] asize First region size in bytes.
 * @param[in] b Second region start.
 * @param[in] bsize Second region size in bytes.
 * @return true when the regions are disjoint.
 */
static bool nxt_component_disjoint(
    const void *a,
    uint32_t asize,
    const void *b,
    uint32_t bsize
)
{
    return (uintptr_t)a + asize <= (uintptr_t)b ||
        (uintptr_t)b + bsize <= (uintptr_t)a;
}

/**
 * @brief Validate control-block storage, lifecycle and caller access.
 * @param[in,out] address Object control block to inspect or initialize.
 * @param[in] size Complete control-block size in bytes.
 * @param[in] alignment Required control-block alignment.
 * @param[in] type Expected registered object type.
 * @param[in] create Whether this request initializes unused storage.
 * @param[in] require_task_access Whether to enforce task ownership.
 * @return Kernel validation status.
 */
static nxt_kernel_status_t nxt_component_object_check(
    void *address,
    uint32_t size,
    uint32_t alignment,
    nxt_object_type_t type,
    bool create,
    bool require_task_access
)
{
    nxt_tcb_t *current = nxt_scheduler_get_current();
    nxt_object_header_t *object = address;

    if ((uintptr_t)address % alignment != 0U ||
        !nxt_component_range(address, size, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }

    if (create) {
        return nxt_object_is_registered(object) ? NXT_KERNEL_BUSY : NXT_KERNEL_OK;
    }

    if (!nxt_object_is_registered(object) ||
        nxt_object_is_valid(object, type) != NXT_KERNEL_OK) {
        return NXT_KERNEL_BAD_OBJECT;
    }

    if (require_task_access && current != NULL && current->obj_header.privilege != NXT_PRIV_KERNEL &&
        !nxt_object_is_owned_by(object, current)) {
        return NXT_KERNEL_PERMISSION_DENIED;
    }
    
    return NXT_KERNEL_OK;
}



/* Task services always retain the existing object access policy. */
static nxt_kernel_status_t nxt_component_object(
    void *address,
    uint32_t size,
    uint32_t alignment,
    nxt_object_type_t type,
    bool create
)
{
    return nxt_component_object_check(address, size, alignment, type,
        create, true);
}


/*==============================================================================
 *                          SEMAPHORE SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the semaphore init syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_create(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, true);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    const uint32_t *policy = (const uint32_t *)(uintptr_t)req->args.d;
    if (!nxt_syscall_stack_contains(policy, 3U * sizeof(uint32_t))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (policy[2] > UINT16_MAX) {
        return NXT_KERNEL_INVALID_PARAM;
    }
    status = __nxt_internal_semaphore_init(
        object,
        req->args.b,
        req->args.c,
        policy[0],
        policy[1],
        (uint16_t)policy[2]
    );
    if (status == NXT_KERNEL_OK) {
        status = nxt_object_register(&object->object);
    }
    if (status == NXT_KERNEL_OK && nxt_scheduler_get_current() != NULL) {
        (void)nxt_object_set_owner(&object->object, nxt_scheduler_get_current());
    }
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore take syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_take(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    bool from_isr = nxt_port_is_kernel_callable_isr();
    nxt_tcb_t *current = from_isr ? NULL : nxt_scheduler_get_current();
    uint32_t timeout = req->args.b;

    /* Without a calling task, only an immediate take is valid. */
    if (current == NULL && timeout != NXT_NO_WAIT) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }

    nxt_kernel_status_t status = nxt_component_object_check(
        object, sizeof(*object), _Alignof(nxt_semaphore_t),
        NXT_OBJECT_SEMAPHORE, false, !from_isr);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (current != NULL) {
        current->pending_syscall = req;
    }
    status = __nxt_internal_semaphore_take(object, timeout);
    if (current != NULL && status != NXT_KERNEL_SYSBLOCK) {
        current->pending_syscall = NULL;
    }
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Give a semaphore from the validated SVC or peripheral ISR path.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_give(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object_check(
        object, 
        sizeof(*object),
        _Alignof(nxt_semaphore_t), 
        NXT_OBJECT_SEMAPHORE, 
        false,
        !nxt_port_is_kernel_callable_isr());
    
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_semaphore_give(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore get count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_get_count(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (req->args.b % _Alignof(uint32_t) != 0U ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, sizeof(uint32_t), true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, sizeof(uint32_t))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_semaphore_get_count(object, (uint32_t *)(uintptr_t)req->raw[1]);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore get max count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_get_max_count(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (req->args.b % _Alignof(uint32_t) != 0U ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, sizeof(uint32_t), true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, sizeof(uint32_t))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_semaphore_get_max_count(
        object,
        (uint32_t *)(uintptr_t)req->raw[1]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_reset(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_semaphore_reset(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_destroy(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_semaphore_destroy(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the semaphore get waiter count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_semaphore_get_waiter_count(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_SEMAPHORE_ENABLE
    nxt_semaphore_t *object = (nxt_semaphore_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_semaphore_t), NXT_OBJECT_SEMAPHORE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_semaphore_get_waiter_count(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}



/*==============================================================================
 *                            QUEUE SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the queue create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_create(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, true);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    uint64_t extent = (uint64_t)req->args.c * req->args.d;
    if (extent == 0U || extent > UINT32_MAX ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, (uint32_t)extent, true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, (uint32_t)extent)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_queue_create(
        object,
        (void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2],
        (uint32_t)(uintptr_t)req->raw[3]
    );
    if (status == NXT_KERNEL_OK && nxt_scheduler_get_current() != NULL) {
        (void)nxt_object_set_owner(&object->obj_header, nxt_scheduler_get_current());
    }
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_destroy(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_queue_destroy(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_send(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    bool from_isr = nxt_port_is_kernel_callable_isr();
    nxt_kernel_status_t status = nxt_component_object_check(
        object, sizeof(*object), _Alignof(nxt_queue_t),
        NXT_OBJECT_QUEUE, false, !from_isr);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->item_size, false)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->item_size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[2] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    if (from_isr) {
        if (object->item_size == 0U ||
            object->item_size > NXT_QUEUE_ISR_MAX_ITEM_BYTES) {
            return NXT_KERNEL_UNSUPPORTED_OP;
        }

        if (object->item_count == 0U ||
            object->item_count > UINT32_MAX / object->item_size) {
            return NXT_KERNEL_BAD_OBJECT;
        }

        uint32_t storage_size = object->item_count * object->item_size;
        if (!nxt_component_range(object->buffer, storage_size, true) ||
            !nxt_component_disjoint(object->buffer, storage_size,
                (const void *)(uintptr_t)req->args.b, object->item_size)) {
            return NXT_KERNEL_INVALID_PTR;
        }
    }

    status = __nxt_internal_queue_send(
        object,
        (const void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_receive(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->item_size, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->item_size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[2] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    status = __nxt_internal_queue_receive(
        object,
        (void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue peek syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_peek(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->item_size, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->item_size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_queue_peek(object, (void *)(uintptr_t)req->raw[1]);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_reset(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_queue_reset(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue get count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_get_count(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_queue_get_count(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue get free syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_get_free(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_queue_get_free(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_is_empty(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_queue_is_empty(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_is_full(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_queue_is_full(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the queue get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_queue_get_stats(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_QUEUE_ENABLE && NXT_QUEUE_ENABLE_STATS
    nxt_queue_t *object = (nxt_queue_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_queue_t), NXT_OBJECT_QUEUE, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    nxt_queue_stats_t *out = (nxt_queue_stats_t *)(uintptr_t)req->args.b;
    if ((uintptr_t)out % _Alignof(nxt_queue_stats_t) != 0U ||
        !nxt_component_range(out, sizeof(*out), true) ||
        !nxt_component_disjoint(object, sizeof(*object), out, sizeof(*out))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    *out = *__nxt_internal_queue_get_stats(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}



/*==============================================================================
 *                           MAILBOX SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the mailbox create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_create(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, true);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    uint64_t extent = req->args.c;
    if (extent == 0U || extent > UINT32_MAX ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, (uint32_t)extent, true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, (uint32_t)extent)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_mailbox_create(
        object,
        (void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    if (status == NXT_KERNEL_OK && nxt_scheduler_get_current() != NULL) {
        (void)nxt_object_set_owner(&object->obj_header, nxt_scheduler_get_current());
    }
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_send(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->size, false)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[2] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    status = __nxt_internal_mailbox_send(
        object,
        (const void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_receive(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->size, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[2] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    status = __nxt_internal_mailbox_receive(
        object,
        (void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox peek syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_peek(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, object->size, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, object->size)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_mailbox_peek(object, (void *)(uintptr_t)req->raw[1]);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox clear syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_clear(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_mailbox_clear(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox get state syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_get_state(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mailbox_get_state(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mailbox get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mailbox_get_stats(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MAILBOX_ENABLE
    nxt_mailbox_t *object = (nxt_mailbox_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mailbox_t), NXT_OBJECT_MAILBOX, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    nxt_mailbox_stats_t *out = (nxt_mailbox_stats_t *)(uintptr_t)req->args.b;
    if ((uintptr_t)out % _Alignof(nxt_mailbox_stats_t) != 0U ||
        !nxt_component_range(out, sizeof(*out), true) ||
        !nxt_component_disjoint(object, sizeof(*object), out, sizeof(*out))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    *out = *__nxt_internal_mailbox_get_stats(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}



/*==============================================================================
 *                        STREAM BUFFER SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the stream buffer init syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_create(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, true);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    uint64_t extent = req->args.c;
    if (extent == 0U || extent > UINT32_MAX ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, (uint32_t)extent, true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, (uint32_t)extent)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    nxt_stream_buffer_status_t result = __nxt_internal_stream_buffer_init(
        object,
        (uint8_t *)(uintptr_t)req->raw[1],
        (size_t)(uintptr_t)req->raw[2]
    );
    if (result != NXT_STREAM_BUFFER_OK) {
        return NXT_KERNEL_INVALID_PARAM;
    }
    if (nxt_scheduler_get_current() != NULL) {
        (void)nxt_object_set_owner(&object->object, nxt_scheduler_get_current());
    }
    req->value = result;
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_reset(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    nxt_stream_buffer_status_t result = __nxt_internal_stream_buffer_reset(object);
    if (result != NXT_STREAM_BUFFER_OK) {
        return NXT_KERNEL_INVALID_PARAM;
    }
    req->value = result;
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer send syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_send(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, req->args.c, false)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, req->args.c)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[3] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_send(
        object,
        (const void *)(uintptr_t)req->raw[1],
        (size_t)(uintptr_t)req->raw[2],
        (uint32_t)(uintptr_t)req->raw[3]
    );
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer receive syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_receive(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (!nxt_component_range((void *)(uintptr_t)req->args.b, req->args.c, true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (!nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, req->args.c)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[3] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_receive(
        object,
        (void *)(uintptr_t)req->raw[1],
        (size_t)(uintptr_t)req->raw[2],
        (uint32_t)(uintptr_t)req->raw[3]
    );
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer bytes available syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_bytes_available(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_bytes_available(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer space available syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_space_available(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_space_available(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer capacity syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_capacity(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_capacity(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_is_empty(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_is_empty(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the stream buffer is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_stream_buffer_is_full(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_STREAM_BUFFER_ENABLE
    nxt_stream_buffer_t *object = (nxt_stream_buffer_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_stream_buffer_t), NXT_OBJECT_STREAM_BUFFER, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_stream_buffer_is_full(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}



/*==============================================================================
 *                           MEMPOOL SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the mempool create syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_create(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, true);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (req->args.d > UINT32_MAX - (NXT_MEMPOOL_ALIGNMENT - 1U)) {
        return NXT_KERNEL_INVALID_SIZE;
    }
    uint64_t extent = (uint64_t)req->args.c * ((req->args.d + NXT_MEMPOOL_ALIGNMENT - 1U) & ~(NXT_MEMPOOL_ALIGNMENT - 1U));
    if (extent == 0U || extent > UINT32_MAX ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, (uint32_t)extent, true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, (uint32_t)extent)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_mempool_create(
        object,
        (void *)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2],
        (uint32_t)(uintptr_t)req->raw[3]
    );
    if (status == NXT_KERNEL_OK && nxt_scheduler_get_current() != NULL) {
        (void)nxt_object_set_owner(&object->obj_header, nxt_scheduler_get_current());
    }
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool destroy syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_destroy(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_mempool_destroy(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool alloc syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_alloc(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (req->args.b % _Alignof(uint32_t) != 0U ||
        !nxt_component_range((void *)(uintptr_t)req->args.b, sizeof(void *), true) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, sizeof(void *))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    if (req->raw[2] != NXT_NO_WAIT) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }
    status = __nxt_internal_mempool_alloc(
        object,
        (void **)(uintptr_t)req->raw[1],
        (uint32_t)(uintptr_t)req->raw[2]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool free syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_free(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_mempool_free(object, (void *)(uintptr_t)req->raw[1]);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool reset syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_reset(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    status = __nxt_internal_mempool_reset(object);
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool get stats syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_get_stats(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    if (req->args.b % _Alignof(uint32_t) != 0U ||
        !nxt_component_range(
            (void *)(uintptr_t)req->args.b,
            sizeof(nxt_mempool_stats_t),
            true
        ) ||
        !nxt_component_disjoint(object, sizeof(*object),
            (void *)(uintptr_t)req->args.b, sizeof(nxt_mempool_stats_t))) {
        return NXT_KERNEL_INVALID_PTR;
    }
    status = __nxt_internal_mempool_get_stats(
        object,
        (nxt_mempool_stats_t *)(uintptr_t)req->raw[1]
    );
    return status;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool get block size syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_get_block_size(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_get_block_size(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool get block count syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_get_block_count(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_get_block_count(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool get free blocks syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_get_free_blocks(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_get_free_blocks(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool get used blocks syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_get_used_blocks(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_get_used_blocks(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool is empty syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_is_empty(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_is_empty(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}


/**
 * @brief Handle the mempool is full syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_mempool_is_full(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

#if CONFIG_NXT_MEMPOOL_ENABLE
    nxt_mempool_t *object = (nxt_mempool_t *)(uintptr_t)req->args.a;
    nxt_kernel_status_t status = nxt_component_object(object, sizeof(*object),
        _Alignof(nxt_mempool_t), NXT_OBJECT_MEMORY_POOL, false);
    if (status != NXT_KERNEL_OK) {
        return status;
    }
    req->value = (uint32_t)(uintptr_t)__nxt_internal_mempool_is_full(object);
    return NXT_KERNEL_OK;
#else
    return NXT_KERNEL_UNSUPPORTED;
#endif
}



/*==============================================================================
 *                          CPU STATS SYSCALL HANDLERS
 *============================================================================*/

/**
 * @brief Handle the cpu stats get syscall.
 * @param[in,out] req Validated request; scalar outputs use req->value.
 * @return Kernel completion or validation status.
 * @pre The syscall dispatcher holds kernel serialization.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_kernel_cpu_stats_get(
    nxt_syscall_req_t *req
)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_system_cpu_stats_t *out = (nxt_system_cpu_stats_t *)(uintptr_t)req->args.a;
    if ((uintptr_t)out % _Alignof(nxt_system_cpu_stats_t) != 0U ||
        !nxt_component_range(out, sizeof(*out), true)) {
        return NXT_KERNEL_INVALID_PTR;
    }
    nxt_cpu_stats_get_system(out);
    return NXT_KERNEL_OK;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
