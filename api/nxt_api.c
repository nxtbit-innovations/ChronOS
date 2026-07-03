#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_syscall.h"

/* =========================================================
 * OS Init
 * ========================================================= */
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
void nxt_os_start(void)
{
    /* start kernal */
    nxt_kernel_start();

    /* do SVC*/
    nxt_syscall_start_bootstrap();
}


/* =========================================================
 * TEST SYSCALL
 * ========================================================= */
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
nxt_syscall_status_t nxt_delay(uint32_t ms)
{
    return nxt_syscall_delay(ms);
}


/* =========================================================
 * TASK CREATE SYSCALL
 * =========================================================
 */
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
nxt_syscall_status_t nxt_task_delete(void *tcb)
{
    return 0;
}


/* =========================================================
 * TASK SUSPEND SYSCALL
 * =========================================================
 */
nxt_syscall_status_t nxt_task_suspend(void *tcb)
{
    return nxt_syscall_task_suspend(tcb);
}


/* =========================================================
 * TASK RESUME SYSCALL
 * =========================================================
 */
nxt_syscall_status_t nxt_task_resume(void *tcb)
{
    return nxt_syscall_task_resume(tcb);
}