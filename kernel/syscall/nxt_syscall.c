/******************************************************************************
 * @file    nxt_syscall.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   User-side ARM SVC syscall wrappers.
 *
 * @details
 * Builds stack-resident ABI requests, marshals scalar and pointer arguments
 * into four 32-bit words, and invokes the common SVC entry. Query wrappers copy
 * scalar results from req.value after the exception returns.
 *
 * @note
 * All wrappers initialize the entire request, including unused ABI fields.
 *
 * @warning
 * Pointer-to-uint32_t conversions keep the service ABI specific to a
 * 32-bit target; processor operations are delegated to the port. The dispatcher returns raw kernel status values without a
 * translation layer.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_syscall_priv.h"
#include "nxt_panic.h"
#include "nxt_port.h"
#include <stdint.h>


/* =========================================================
 * INTERNAL MACROS
 * ========================================================= */
/**
 * @brief Initialize the request fields validated at privileged entry.
 * @param[in,out] req_ptr Request block to initialize.
 * @param[in] syscall_id Service identifier to encode.
 * @note Initializes state, value and unused words before setting ABI metadata.
 */
#define NXT_SYSCALL_REQ_INIT(req_ptr, syscall_id)   \
                                do {                                          \
                                    *(req_ptr) = (nxt_syscall_req_t){0};      \
                                    (req_ptr)->id = (syscall_id);             \
                                    (req_ptr)->magic = NXT_SYSCALL_MAGIC;     \
                                    (req_ptr)->version = NXT_SYSCALL_VERSION; \
                                    (req_ptr)->size = sizeof(*req_ptr);       \
                                    (req_ptr)->ret = NXT_KERNEL_INVALID_PTR;  \
                                } while (0)

/* =========================================================
 * INTERNAL SVC SYSCALL WRAPPER
 * =========================================================
 *
 * This function is the USER ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ KERNEL transition point.
 *
 * Flow:
 *   1. Place request pointer in R0
 *   2. Trigger SVC #NXT_SVC_SYSCALL
 *   3. CPU enters SVC handler
 *   4. Kernel executes syscall
 *   5. Result is written into req->ret
 *
 * NOTE:
 * - SVC number selects entry path only
 * - Actual syscall is selected by req->id
 */
/**
 * @brief Route a wrapper request through SVC or direct ISR dispatch.
 *
 * @param[in,out] req Stack-resident request consumed by the SVC handler.
 * @return Value stored in req->ret, cast to nxt_syscall_status_t.
 * @warning The compiler memory clobber orders compiler accesses only; request
 * validity across a blocking operation depends on the caller's task stack.
 */
NXT_SECTION_SYSCALL
static inline nxt_syscall_status_t nxt_syscall_invoke(nxt_syscall_req_t *req)
{
    if (nxt_port_is_in_isr()) {
        req->ret = nxt_kernel_dispatch_isr(req);
        return (nxt_syscall_status_t)req->ret;
    }

    if (nxt_port_get_interrupt_mask() != 0U) {
        req->ret = NXT_KERNEL_INVALID_CONTEXT;
        return req->ret;
    }


    /* Invoke the architecture-specific syscall mechanism. */
    nxt_port_syscall(NXT_SVC_SYSCALL, req);

    // if (req->ret == NXT_KERNEL_SYSBLOCK) {
    //     /* Request context switch */
    //     nxt_scheduler_schedule();
    // }

    /* Result is written by kernel into req->ret */
    return (nxt_syscall_status_t)req->ret;
}

/* =========================================================
 * BOOTSTRAP SYSCALL (SPECIAL ENTRY)
 * =========================================================
 *
 * Used ONLY during system startup.
 *
 * This switches execution from:
 *   startup code ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ kernel scheduler ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ first task
 */
/* Enter the special bootstrap SVC rather than the generic request path. */
NXT_SECTION_SYSCALL
void nxt_syscall_start_bootstrap(void){
    /* Invoke the architecture-specific syscall mechanism. */
    nxt_port_syscall(NXT_SVC_START_BOOTSTRAP, NULL);
}

/* =========================================================
 * TASK CREATE SYSCALL (USER SIDE)
 * ========================================================= */
/* Pack task-creation arguments and force user privilege/default permissions. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_create(
    void     *tcb,
    void    (*entry)(void *),
    void     *arg,
    uint8_t  *name,
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
){
    nxt_syscall_req_t req;

    nxt_task_create_params_t params =
    {
        .tcb              = tcb,
        .entry            = entry,
        .arg              = arg,
        .name             = name,
        .stack            = stack,
        .stack_size_words = stack_size_words,
        .priority         = priority,
        .privilege        = NXT_PRIV_USER,
        .permission       = NXT_PERM_USER_TASK
    };

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_CREATE);
    req.args.a = (uint32_t)(uintptr_t)&params;


    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal an initialized task object for privileged suspension. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_suspend(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_SUSPEND);
    req.args.a = (uint32_t)(uintptr_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal an initialized task object for privileged resumption. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_destroy(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_task_resume(void *tcb){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TASK_RESUME);
    req.args.a = (uint32_t)(uintptr_t)tcb;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Pass the supplied value directly as a relative kernel tick count. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_delay(uint32_t ms){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_DELAY);
    req.args.a = ms;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Invoke the current kernel yield path without request arguments. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_yield(void){
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_YIELD);

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a mutex control-block pointer for initialization. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_create(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_CREATE);
    req.args.a = (uint32_t)(uintptr_t)mutex;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal mutex and timeout values for a potentially blocking acquisition. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_lock(void *mutex, uint32_t timeout) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_LOCK);
    req.args.a = (uint32_t)(uintptr_t)mutex;
    req.args.b = timeout;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a mutex pointer for ownership release. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mutex_unlock(void *mutex) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MUTEX_UNLOCK);
    req.args.a = (uint32_t)(uintptr_t)mutex;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Keep the packed timer parameters on the caller stack throughout SVC. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_create(
    nxt_timer_t *timer,
    nxt_timer_mode_t mode,
    uint32_t period_tick,
    nxt_timer_callback_t callback,
    void *argument
)
{
    nxt_timer_create_params_t params = {
        .timer = timer,
        .mode = mode,
        .period_tick = period_tick,
        .callback = callback,
        .argument = argument
    };
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_CREATE);
    req.args.a = (uint32_t)(uintptr_t)&params;
    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a timer pointer for deletion. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_destroy(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a timer pointer for insertion into timeout processing. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_start(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_START);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a timer pointer for removal from timeout processing. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_stop(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_STOP);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a timer pointer for stop-and-start restart behavior. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_restart(nxt_timer_t  *timer) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_RESTART);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Marshal a timer and its replacement period in ticks. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_change_period(
    nxt_timer_t  *timer,
    uint32_t period_tick) {
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_CHANGE_PERIOD);
    req.args.a = (uint32_t)(uintptr_t)timer;
    req.args.b = period_tick;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/* Publish the timer state only after successful completion. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_get_state(
    nxt_timer_t  *timer,
    nxt_timer_state_t *state) {
    if (state == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_GET_STATUS);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *state = req.value;
    }

    return (nxt_syscall_status_t)req.ret;
}

/* Publish the remaining-time query only after successful completion. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_timer_get_remaining(
    nxt_timer_t *timer,
    uint32_t *remaining ) {
    if (remaining == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TIMER_GET_REMAINING);
    req.args.a = (uint32_t)(uintptr_t)timer;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *remaining = req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/* Marshal an event-flags object pointer for initialization. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_create(
    nxt_event_flags_t *event)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_CREATE);

    req.args.a = (uint32_t)(uintptr_t)event;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal an event object and the bit mask to set. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_set(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_SET);

    req.args.a = (uint32_t)(uintptr_t)event;
    req.args.b = flags;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal an event object and the bit mask to clear. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_clear(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_CLEAR);

    req.args.a = (uint32_t)(uintptr_t)event;
    req.args.b = flags;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Marshal a complete event-wait condition into all four argument words. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_wait(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t flags,
    uint32_t option,
    uint32_t timeout)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_WAIT);

    req.args.a = (uint32_t)(uintptr_t)event;
    req.args.b = flags;
    req.args.c = option;
    req.args.d = timeout;

    nxt_syscall_invoke(&req);

    return (nxt_syscall_status_t)req.ret;
}


/* Copy the scalar event-bit result only when a destination is supplied. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_event_flags_get(
    nxt_event_flags_t *event,
    nxt_event_flags_bits_t *flags)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(
        &req,
        NXT_SYSCALL_EVENT_FLAGS_GET);

    req.args.a = (uint32_t)(uintptr_t)event;

    nxt_syscall_invoke(&req);

    if (flags != NULL && req.ret == NXT_KERNEL_OK) {
        *flags = req.value;
    }

    return (nxt_syscall_status_t)req.ret;
}

/* Handle an unsupported SVC operation*/
NXT_NORETURN
void nxt_syscall_invalid_svc(void)
{
    NXT_KERNEL_PANIC(
        NXT_PANIC_INVALID_SVC,
        "Unsupported SVC operation number");
}

nxt_syscall_status_t nxt_syscall_get_tick(uint32_t *tick)
{
    if (tick == NULL) {
        return NXT_SYSCALL_ERR_NULL_PTR;
    }

    nxt_syscall_req_t req;
    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_GET_TICK);
    nxt_syscall_invoke(&req);
    if (req.ret == NXT_SYSCALL_OK) {
        *tick = req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}

nxt_syscall_status_t nxt_syscall_event_flags_destroy(nxt_event_flags_t *event)
{
    nxt_syscall_req_t req;
    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_EVENT_FLAGS_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)event;
    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/*==============================================================================
 *                          SEMAPHORE SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the semaphore create syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_create(
    nxt_semaphore_t *sem,
    uint32_t initial_count,
    uint32_t max_count,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
)
{
    const uint32_t policy[3] = { privilege, permission, flags };
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_CREATE);
    req.args.a = (uint32_t)(uintptr_t)sem;
    req.args.b = initial_count;
    req.args.c = max_count;
    req.args.d = (uint32_t)(uintptr_t)policy;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore take syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_take(
    nxt_semaphore_t *sem,
    uint32_t timeout
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_TAKE);
    req.args.a = (uint32_t)(uintptr_t)sem;
    req.args.b = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore give syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_give(
    nxt_semaphore_t *sem
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_GIVE);
    req.args.a = (uint32_t)(uintptr_t)sem;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore get count syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_get_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
)
{
    if (count == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_GET_COUNT);
    req.args.a = (uint32_t)(uintptr_t)sem;
    req.args.b = (uint32_t)(uintptr_t)count;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore get max count syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_get_max_count(
    const nxt_semaphore_t *sem,
    uint32_t *max_count
)
{
    if (max_count == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_GET_MAX_COUNT);
    req.args.a = (uint32_t)(uintptr_t)sem;
    req.args.b = (uint32_t)(uintptr_t)max_count;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore reset syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_reset(
    nxt_semaphore_t *sem
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_RESET);
    req.args.a = (uint32_t)(uintptr_t)sem;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore destroy syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_destroy(
    nxt_semaphore_t *sem
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)sem;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the semaphore get waiter count syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_semaphore_get_waiter_count(
    const nxt_semaphore_t *sem,
    uint32_t *count
)
{
    if (count == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_SEMAPHORE_GET_WAITER_COUNT);
    req.args.a = (uint32_t)(uintptr_t)sem;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *count = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}



/*==============================================================================
 *                            QUEUE SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the queue create syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_create(
    nxt_queue_t *queue,
    void *buffer,
    uint32_t item_size,
    uint32_t item_count
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_CREATE);
    req.args.a = (uint32_t)(uintptr_t)queue;
    req.args.b = (uint32_t)(uintptr_t)buffer;
    req.args.c = item_size;
    req.args.d = item_count;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue destroy syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_destroy(
    nxt_queue_t *queue
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue send syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_send(
    nxt_queue_t *queue,
    const void *item,
    uint32_t timeout
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_SEND);
    req.args.a = (uint32_t)(uintptr_t)queue;
    req.args.b = (uint32_t)(uintptr_t)item;
    req.args.c = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue receive syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_receive(
    nxt_queue_t *queue,
    void *item,
    uint32_t timeout
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_RECEIVE);
    req.args.a = (uint32_t)(uintptr_t)queue;
    req.args.b = (uint32_t)(uintptr_t)item;
    req.args.c = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue peek syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_peek(
    const nxt_queue_t *queue,
    void *item
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_PEEK);
    req.args.a = (uint32_t)(uintptr_t)queue;
    req.args.b = (uint32_t)(uintptr_t)item;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue reset syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_reset(
    nxt_queue_t *queue
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_RESET);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue get count syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_get_count(
    const nxt_queue_t *queue,
    uint32_t *count
)
{
    if (count == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_GET_COUNT);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *count = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue get free syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_get_free(
    const nxt_queue_t *queue,
    uint32_t *free_slots
)
{
    if (free_slots == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_GET_FREE);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *free_slots = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue is empty syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_is_empty(
    const nxt_queue_t *queue,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_IS_EMPTY);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue is full syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_is_full(
    const nxt_queue_t *queue,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_IS_FULL);
    req.args.a = (uint32_t)(uintptr_t)queue;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the queue get stats syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_queue_get_stats(
    const nxt_queue_t *queue,
    nxt_queue_stats_t *stats
)
{
    if (stats == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_QUEUE_GET_STATS);
    req.args.a = (uint32_t)(uintptr_t)queue;
    req.args.b = (uint32_t)(uintptr_t)stats;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}



/*==============================================================================
 *                           MAILBOX SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the mailbox create syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_create(
    nxt_mailbox_t *mailbox,
    void *buffer,
    uint32_t size
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_CREATE);
    req.args.a = (uint32_t)(uintptr_t)mailbox;
    req.args.b = (uint32_t)(uintptr_t)buffer;
    req.args.c = size;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox send syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_send(
    nxt_mailbox_t *mailbox,
    const void *message,
    uint32_t timeout
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_SEND);
    req.args.a = (uint32_t)(uintptr_t)mailbox;
    req.args.b = (uint32_t)(uintptr_t)message;
    req.args.c = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox receive syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_receive(
    nxt_mailbox_t *mailbox,
    void *message,
    uint32_t timeout
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_RECEIVE);
    req.args.a = (uint32_t)(uintptr_t)mailbox;
    req.args.b = (uint32_t)(uintptr_t)message;
    req.args.c = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox peek syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_peek(
    nxt_mailbox_t *mailbox,
    void *message
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_PEEK);
    req.args.a = (uint32_t)(uintptr_t)mailbox;
    req.args.b = (uint32_t)(uintptr_t)message;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox clear syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_clear(
    nxt_mailbox_t *mailbox
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_CLEAR);
    req.args.a = (uint32_t)(uintptr_t)mailbox;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox get state syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_get_state(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_state_t *state
)
{
    if (state == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_GET_STATE);
    req.args.a = (uint32_t)(uintptr_t)mailbox;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *state = (nxt_mailbox_state_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mailbox get stats syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mailbox_get_stats(
    const nxt_mailbox_t *mailbox,
    nxt_mailbox_stats_t *stats
)
{
    if (stats == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MAILBOX_GET_STATS);
    req.args.a = (uint32_t)(uintptr_t)mailbox;
    req.args.b = (uint32_t)(uintptr_t)stats;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}



/*==============================================================================
 *                        STREAM BUFFER SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the stream buffer create syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_create(
    nxt_stream_buffer_t *stream,
    uint8_t *storage,
    size_t storage_size
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_CREATE);
    req.args.a = (uint32_t)(uintptr_t)stream;
    req.args.b = (uint32_t)(uintptr_t)storage;
    req.args.c = (uint32_t)storage_size;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer reset syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_reset(
    nxt_stream_buffer_t *stream
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_RESET);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer send syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_send(
    nxt_stream_buffer_t *stream,
    const void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
)
{
    if (transferred == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_SEND);
    req.args.a = (uint32_t)(uintptr_t)stream;
    req.args.b = (uint32_t)(uintptr_t)data;
    req.args.c = (uint32_t)size;
    req.args.d = timeout;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *transferred = (size_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer receive syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_receive(
    nxt_stream_buffer_t *stream,
    void *data,
    size_t size,
    uint32_t timeout,
    size_t *transferred
)
{
    if (transferred == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_RECEIVE);
    req.args.a = (uint32_t)(uintptr_t)stream;
    req.args.b = (uint32_t)(uintptr_t)data;
    req.args.c = (uint32_t)size;
    req.args.d = timeout;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *transferred = (size_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer bytes available syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_bytes_available(
    const nxt_stream_buffer_t *stream,
    size_t *bytes
)
{
    if (bytes == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_BYTES_AVAILABLE);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *bytes = (size_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer space available syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_space_available(
    const nxt_stream_buffer_t *stream,
    size_t *space
)
{
    if (space == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_SPACE_AVAILABLE);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *space = (size_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer capacity syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_capacity(
    const nxt_stream_buffer_t *stream,
    size_t *capacity
)
{
    if (capacity == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_CAPACITY);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *capacity = (size_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer is empty syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_is_empty(
    const nxt_stream_buffer_t *stream,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_IS_EMPTY);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the stream buffer is full syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_stream_buffer_is_full(
    const nxt_stream_buffer_t *stream,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_STREAM_BUFFER_IS_FULL);
    req.args.a = (uint32_t)(uintptr_t)stream;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}



/*==============================================================================
 *                           MEMPOOL SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the mempool create syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_create(
    nxt_mempool_t *pool,
    void *memory,
    uint32_t block_count,
    uint32_t block_size
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_CREATE);
    req.args.a = (uint32_t)(uintptr_t)pool;
    req.args.b = (uint32_t)(uintptr_t)memory;
    req.args.c = block_count;
    req.args.d = block_size;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool destroy syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_destroy(
    nxt_mempool_t *pool
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_DESTROY);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool alloc syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_alloc(
    nxt_mempool_t *pool,
    void **block,
    uint32_t timeout
)
{
    if (block == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_ALLOC);
    req.args.a = (uint32_t)(uintptr_t)pool;
    req.args.b = (uint32_t)(uintptr_t)block;
    req.args.c = timeout;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool free syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_free(
    nxt_mempool_t *pool,
    void *block
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_FREE);
    req.args.a = (uint32_t)(uintptr_t)pool;
    req.args.b = (uint32_t)(uintptr_t)block;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool reset syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_reset(
    nxt_mempool_t *pool
)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_RESET);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool get stats syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_get_stats(
    const nxt_mempool_t *pool,
    nxt_mempool_stats_t *stats
)
{
    if (stats == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_GET_STATS);
    req.args.a = (uint32_t)(uintptr_t)pool;
    req.args.b = (uint32_t)(uintptr_t)stats;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool get block size syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_get_block_size(
    const nxt_mempool_t *pool,
    uint32_t *block_size
)
{
    if (block_size == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_GET_BLOCK_SIZE);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *block_size = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool get block count syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_get_block_count(
    const nxt_mempool_t *pool,
    uint32_t *block_count
)
{
    if (block_count == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_GET_BLOCK_COUNT);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *block_count = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool get free blocks syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_get_free_blocks(
    const nxt_mempool_t *pool,
    uint32_t *free_blocks
)
{
    if (free_blocks == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_GET_FREE_BLOCKS);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *free_blocks = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool get used blocks syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_get_used_blocks(
    const nxt_mempool_t *pool,
    uint32_t *used_blocks
)
{
    if (used_blocks == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_GET_USED_BLOCKS);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *used_blocks = (uint32_t)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool is empty syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_is_empty(
    const nxt_mempool_t *pool,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_IS_EMPTY);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}


/**
 * @brief Marshal the mempool is full syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_mempool_is_full(
    const nxt_mempool_t *pool,
    bool *result
)
{
    if (result == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_MEMPOOL_IS_FULL);
    req.args.a = (uint32_t)(uintptr_t)pool;

    nxt_syscall_invoke(&req);

    if (req.ret == NXT_KERNEL_OK) {
        *result = (bool)req.value;
    }
    return (nxt_syscall_status_t)req.ret;
}



/*==============================================================================
 *                          CPU STATS SYSCALL WRAPPERS
 *============================================================================*/

/**
 * @brief Marshal the get cpu stats syscall.
 * @return Kernel completion or validation status.
 * @note Output arguments are published only after successful completion.
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_get_cpu_stats(
    nxt_system_cpu_stats_t *stats
)
{
    if (stats == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_CPU_STATS_GET);
    req.args.a = (uint32_t)(uintptr_t)stats;

    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}


/*==============================================================================
 *                       BINARY SEMAPHORE SYSCALL WRAPPER
 *============================================================================*/

/**
 * @brief Marshal binary semaphore creation through the counting-create service.
 * @return Status returned by nxt_syscall_semaphore_create().
 */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_binary_semaphore_create(
    nxt_semaphore_t *sem,
    bool initial_state,
    uint32_t privilege,
    uint32_t permission,
    uint16_t flags
)
{
    return nxt_syscall_semaphore_create(
        sem,
        initial_state ? 1U : 0U,
        1U,
        privilege,
        permission,
        flags
    );
}

/*==============================================================================
 *                          DIAGNOSTIC SYSCALL WRAPPER
 *============================================================================*/

/* Exercise the same initialized request and SVC transport as other services. */
NXT_SECTION_SYSCALL
nxt_syscall_status_t nxt_syscall_test(uint32_t a, uint32_t b)
{
    nxt_syscall_req_t req;

    NXT_SYSCALL_REQ_INIT(&req, NXT_SYSCALL_TEST);
    req.args.a = a;
    req.args.b = b;
    nxt_syscall_invoke(&req);
    return (nxt_syscall_status_t)req.ret;
}

/*==============================================================================
 *                                 END OF FILE
 *============================================================================*/
