#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"

/* =========================================================
 * OS Init
 * ========================================================= */
NXT_SECTION_USER_API
void nxt_os_init(void)
{
    nxt_kernel_init();
}

/* =========================================================
 * OS START
 * =========================================================
 *
 * This function starts the RTOS scheduler.
 *
 * IMPORTANT:
 * - This must transition into privileged execution
 * - Uses SVC bootstrap syscall
 * - NEVER returns
 */
NXT_SECTION_USER_API
void nxt_os_start(void)
{
    /* start kernal */
    nxt_kernel_start();
}


/* =========================================================
 * TEST SYSCALL
 * ========================================================= */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_test(uint32_t a, uint32_t b)
{
    return 0;
}


/* =========================================================
 * YIELD SYSCALL
 * =========================================================
 *
 * Forces scheduler to switch to next ready task.
 */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_yield(void)
{
    return nxt_syscall_yield();
}


/* =========================================================
 * DELAY SYSCALL
 * =========================================================
 *
 * Blocks current task for given milliseconds.
 */
NXT_SECTION_USER_API
nxt_syscall_status_t nxt_delay(uint32_t ms)
{
    return nxt_syscall_delay(ms);
}


/* =========================================================
 * TASK CREATE SYSCALL
 * =========================================================
 */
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


/* =========================================================
 * TASK DELETE SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_delete(void *tcb)
{
    return nxt_syscall_task_delete(tcb);
}


/* =========================================================
 * TASK SUSPEND SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_suspend(void *tcb)
{
    return nxt_syscall_task_suspend(tcb);
}


/* =========================================================
 * TASK RESUME SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_task_resume(void *tcb)
{
    return nxt_syscall_task_resume(tcb);
}

/* =========================================================
 * MUTEX CREATE
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_create(void *mutex){
    return nxt_syscall_mutex_create(mutex);
}

/* =========================================================
 * MUTEX LOCK
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_lock(void *mutex, uint32_t timeout) {
    return nxt_syscall_mutex_lock(mutex, timeout);
}

/* =========================================================
 * MUTEX UNLOCK
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_unlock(void *mutex) {
    return nxt_syscall_mutex_unlock(mutex);
}

/* =========================================================
 * TIMER CREATE
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_create(
        nxt_timer_t             *timer,
        nxt_timer_mode_t         mode,
        uint32_t                 period_tick,
        nxt_timer_callback_t     callback,
        void                    *argument)
{

    nxt_timer_create_params_t params;

    params.timer       = timer;
    params.mode        = mode;
    params.period_tick = period_tick;
    params.callback    = callback;
    params.argument    = argument;

    return nxt_syscall_timer_create(&params);
}

/* =========================================================
 * TIMER DELETE
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_delete(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_delete(timer);
}

/* =========================================================
 * TIMER START
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_start(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_start(timer);
}

/* =========================================================
 * TIMER STOP
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_stop(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_stop(timer);
}

/* =========================================================
 * TIMER RESTART
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_restart(
        nxt_timer_t *timer)
{
    return nxt_syscall_timer_restart(timer);
}

/* =========================================================
 * TIMER CHANGE PERIOD
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_change_period(
        nxt_timer_t *timer,
        uint32_t period_tick)
{
    return nxt_syscall_timer_change_period(
                timer,
                period_tick);
}

/* =========================================================
 * TIMER GET STATE
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_state(
        nxt_timer_t *timer,
        nxt_timer_state_t *state)
{
    return nxt_syscall_timer_get_state(
                timer,
                state);
}

/* =========================================================
 * TIMER GET REMAINING
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_timer_get_remaining(
        nxt_timer_t *timer,
        uint32_t *remaining)
{
    return nxt_syscall_timer_get_remaining(
                timer,
                remaining);
}

/* =========================================================
 * EVENT FLAGS CREATE
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_create(
        nxt_event_flags_t *event)
{
    return nxt_syscall_event_flags_create(
                event);
}


/* =========================================================
 * EVENT FLAGS SET
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_set(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    return nxt_syscall_event_flags_set(
                event,
                flags);
}


/* =========================================================
 * EVENT FLAGS CLEAR
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_clear(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t flags)
{
    return nxt_syscall_event_flags_clear(
                event,
                flags);
}


/* =========================================================
 * EVENT FLAGS WAIT
 * =========================================================
 */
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


/* =========================================================
 * EVENT FLAGS GET
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_event_flags_get(
        nxt_event_flags_t *event,
        nxt_event_flags_bits_t *flags)
{
    return nxt_syscall_event_flags_get(
                event,
                flags);
}
