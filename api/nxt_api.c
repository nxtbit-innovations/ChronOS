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
 * OS Start
 * ========================================================= */
void nxt_os_start(void)
{
    /* start kernal */
    nxt_kernel_start();

    /* do SVC*/
    nxt_syscall_start_bootstrap();
}


/* =========================================================
 * TEST SYSCALL
 * =========================================================
 *
 * Used for verifying syscall mechanism:
 * - SVC entry works
 * - dispatcher works
 * - kernel return path works
 */
// nxt_syscall_status_t nxt_test(uint32_t a, uint32_t b)
// {
//     nxt_syscall_req_t req =
//     {
//         .id = NXT_SYSCALL_TEST,
//         .args.a = a,
//         .args.b = b,
//         .magic = NXT_SYSCALL_MAGIC,
//         .ret = 0
//     };

//     svc_call(&req);
//     return (nxt_syscall_status_t)req.ret;
// }


/* =========================================================
 * YIELD SYSCALL
 * =========================================================
 *
 * Forces scheduler to switch to next ready task.
 */
nxt_syscall_status_t nxt_yield(void)
{
    // nxt_syscall_req_t req =
    // {
    //     .id = NXT_SYSCALL_YIELD,
    //     .magic = NXT_SYSCALL_MAGIC,
    //     .ret = 0
    // };

    // svc_call(&req);
    // return (nxt_syscall_status_t)req.ret;
    return 0;
}


/* =========================================================
 * DELAY SYSCALL
 * =========================================================
 *
 * Blocks current task for given milliseconds.
 */
nxt_syscall_status_t nxt_delay(uint32_t ms)
{
    // nxt_syscall_req_t req =
    // {
    //     .id = NXT_SYSCALL_DELAY,
    //     .args.a = ms,
    //     .magic = NXT_SYSCALL_MAGIC,
    //     .ret = 0
    // };

    // svc_call(&req);
    // return (nxt_syscall_status_t)req.ret;
    return 0;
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
    // nxt_syscall_req_t req =
    // {
    //     .id = NXT_SYSCALL_TASK_DELETE,
    //     .args.a = (uint32_t)tcb,
    //     .magic = NXT_SYSCALL_MAGIC,
    //     .ret = 0
    // };

    // svc_call(&req);
    // return (nxt_syscall_status_t)req.ret;
    return 0;
}


/* =========================================================
 * TASK SUSPEND SYSCALL
 * =========================================================
 */
nxt_syscall_status_t nxt_task_suspend(void *tcb)
{
    // nxt_syscall_req_t req =
    // {
    //     .id = NXT_SYSCALL_TASK_SUSPEND,
    //     .args.a = (uint32_t)tcb,
    //     .magic = NXT_SYSCALL_MAGIC,
    //     .ret = 0
    // };

    // svc_call(&req);
    // return (nxt_syscall_status_t)req.ret;
    return 0;
}


/* =========================================================
 * TASK RESUME SYSCALL
 * =========================================================
 */
nxt_syscall_status_t nxt_task_resume(void *tcb)
{
    // nxt_syscall_req_t req =
    // {
    //     .id = NXT_SYSCALL_TASK_RESUME,
    //     .args.a = (uint32_t)tcb,
    //     .magic = NXT_SYSCALL_MAGIC,
    //     .ret = 0
    // };

    // svc_call(&req);
    // return (nxt_syscall_status_t)req.ret;
    return 0;
}