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
    void     *stack,
    uint32_t  stack_size_words,
    uint32_t  priority
){
    return nxt_syscall_task_create(
        tcb,
        entry,
        arg,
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
    return 0;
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
 * TASK RESUME SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_create(void *mutex){
    return nxt_syscall_mutex_create(mutex);
}

/* =========================================================
 * TASK RESUME SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_lock(void *mutex, uint32_t timeout) {
    return nxt_syscall_mutex_lock(mutex, timeout);
}

/* =========================================================
 * TASK RESUME SYSCALL
 * =========================================================
 */
NXT_SECTION_USER_API
nxt_api_status_t nxt_mutex_unlock(void *mutex) {
    return nxt_syscall_mutex_unlock(mutex);
}