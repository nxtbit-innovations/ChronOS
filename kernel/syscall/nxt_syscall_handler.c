#include "nxt_port.h"
#include "nxt_kernel.h"
#include "nxt_api_section.h"


/* =========================================================
 * SYSCALL FUNCTION TYPE
 * =========================================================
 * All syscalls follow this unified signature.
 * They receive a request pointer and return a status/value.
 */
typedef nxt_kernel_status_t (*nxt_syscall_fn_t)(nxt_syscall_req_t *req);

/* =========================================================
 * STATIC SYSCALL TABLE (FAST O(1) DISPATCH)
 * =========================================================
 *
 * IMPORTANT:
 * - Index MUST match nxt_syscall_id_t enum values
 * - No runtime initialization required
 */
NXT_SECTION_SYSCALL_TABLE
static nxt_syscall_fn_t syscall_table[NXT_SYSCALL_MAX] =
{
    [NXT_SYSCALL_TEST]         = nxt_kernel_default,
    [NXT_SYSCALL_DELAY]        = nxt_kernel_task_delay,
    [NXT_SYSCALL_YIELD]        = nxt_kernel_task_yield,
    [NXT_SYSCALL_GET_TICK]     = nxt_kernel_default,
    [NXT_SYSCALL_TASK_CREATE]  = nxt_kernel_task_create,
    [NXT_SYSCALL_TASK_DELETE]  = nxt_kernel_task_delete,
    [NXT_SYSCALL_TASK_SUSPEND] = nxt_kernel_task_suspend,
    [NXT_SYSCALL_TASK_RESUME]  = nxt_kernel_task_resume
};

/* =========================================================
 * KERNEL DISPATCHER (INTERNAL ONLY)
 * =========================================================
 *
 * Executes inside SVC handler.
 * Routes syscall requests to kernel services.
 */
/**
 * @brief Main syscall dispatcher (kernel side)
 *
 * Routes syscall requests to kernel services.
 *
 * @param req Syscall request structure
 * @return kernel execution result
 */
NXT_SECTION_SYSCALL
static int nxt_syscall_dispatch(nxt_syscall_req_t *req)
{
    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    uint32_t id = req->id;

    /* Validate syscall range */
    if (id >= NXT_SYSCALL_MAX)
        return NXT_KERNEL_UNSUPPORTED;

    /* Fetch handler */
    nxt_syscall_fn_t fn = syscall_table[id];

    /* Safety check */
    if (fn == NULL)
        return NXT_KERNEL_UNSUPPORTED;

    /* =====================================================
     * FAST EXECUTION PATH
     * ===================================================== */
    int ret = fn(req);

    /* Store result in request (ABI contract) */
    req->ret = ret;

    return ret;
}

/* Called from assembly SVC handler */
NXT_SECTION_SYSCALL
void nxt_svc_handler_c(uint32_t *stack_frame)
{
    /* Extract return address (PC) */
    uint32_t ret_pc = stack_frame[6];

    /* Decode SVC number (Thumb instruction before PC) */
    uint8_t svc_number = ((uint8_t *)ret_pc)[-2];

    switch (svc_number)
    {
        case NXT_SVC_START_BOOTSTRAP:
            if(nxt_kernel_is_running()){
                while(1){
                   /* Kernel panic: double bootstrap */
                }
            }
            nxt_kernel_set_running();
            nxt_start_first_task();
            break;

        case NXT_SVC_SYSCALL:

            nxt_syscall_dispatch((nxt_syscall_req_t *)stack_frame[0]);
            break;

        default:

            while (1)
            {
                /* Kernel panic: unknown SVC */
            }
    }
}