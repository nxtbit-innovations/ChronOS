#include "nxt_port.h"
#include "nxt_syscall_priv.h"
#include "nxt_scheduler.h"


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
static int nxt_syscall_dispatch(nxt_syscall_req_t *req, uint32_t exec_return)
{
    nxt_kernel_status_t status;

    if (req == NULL)
        return NXT_KERNEL_INVALID_PARAM;

    uint32_t id = req->id;

    /* Fetch handler */
    const nxt_syscall_entry_t* sys_entry = nxt_syscall_get_entry(id);

    /*  Security gate: Nothing enters kernel services  before validation succeeds */
    status = nxt_syscall_validate( req, sys_entry, exec_return);
    if(status != NXT_KERNEL_OK) {
        req->ret = status;
        return status;
    }
    
    /* Safety check */
    if (sys_entry == NULL)
        return NXT_KERNEL_UNSUPPORTED;

    /* =====================================================
     * FAST EXECUTION PATH
     * ===================================================== */
    status = sys_entry->handler(req);

    /* Store result in request (ABI contract) */
    req->ret = status;

    return status;
}

/* =========================================================
 * KERNEL DISPATCHER
 * =========================================================
 *
 * Executes inside SVC handler.
 * Routes syscall requests to kernel services.
 */
/**
 * @brief Main svc handler
 *
 * Routes syscall requests to kernel services from SVC.
 *
 * @param stack_frame stack frame
 * @param exec_return  exec_return value
 * @return kernel execution result
 */
NXT_SECTION_SYSCALL
void nxt_svc_handler_c(uint32_t *stack_frame, uint32_t exec_return)
{
    /* Extract return address (PC) */
    uint32_t ret_pc = stack_frame[6];

    /* Decode SVC number (Thumb instruction before PC) */
    uint8_t svc_number = ((uint8_t *)ret_pc)[-2];

    switch (svc_number)
    {
        case NXT_SVC_START_BOOTSTRAP:
            if(nxt_kernel_get_state() == NXT_KERNEL_RUNNING){
                while(1){
                   /* Kernel panic: double bootstrap */
                }
            }
            nxt_kernel_set_running();

            /* Start scheduler */
            nxt_scheduler_start();

            if (nxt_scheduler_get_current() == NULL){
                  while(1){
                   /* Kernel panic: no current task seected */
                }
            }
            nxt_start_first_task();
            break;

        case NXT_SVC_SYSCALL:

            nxt_syscall_dispatch((nxt_syscall_req_t *)stack_frame[0], exec_return);
            break;

        default:

            while (1)
            {
                /* Kernel panic: unknown SVC */
            }
    }
}