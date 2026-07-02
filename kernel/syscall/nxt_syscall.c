#include "nxt_syscall.h"

/* Kernel includes */
#include "nxt_task.h"
#include "nxt_scheduler.h"
#include "nxt_kernel.h"


/* =========================
 * Main syscall dispatcher
 * ========================= */
int nxt_syscall_dispatch(nxt_syscall_req_t *req)
{
    // if (nxt_syscall_validate(req) != 0)
    //     return -1;

    switch (req->id)
    {
        case SYS_TEST:
            return nxt_syscall_test();
        // case SYS_YIELD:
        //     nxt_scheduler_yield();
        //     return 0;

        // case SYS_DELAY:
        //     return nxt_kernel_delay(req->arg0);

        // case SYS_TASK_CREATE:
        //     return nxt_task_create(req->arg0, req->arg1, req->arg2);

        // case SYS_TASK_DELETE:
        //     return nxt_task_delete(req->arg0);

        // case SYS_TASK_SUSPEND:
        //     return nxt_task_suspend(req->arg0);

        // case SYS_TASK_RESUME:
        //     return nxt_task_resume(req->arg0);

        default:
            return -2;
    }
}