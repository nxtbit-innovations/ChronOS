#include "nxt_syscall.h"
#include "nxt_syscall_priv.h"
#include "nxt_scheduler.h"


/* need to move this define to port specific header /port/ */
#define NXT_EXC_RETURN_STACK_PSP        (1UL << 2)
#define NXT_EXC_RETURN_THREAD_MODE      (1UL << 3)
#define NXT_EXC_RETURN_FPU_STACKED      (1UL << 4)

/* Example memory region (update for your MCU) */
#define USER_RAM_START 0x20000000
#define USER_RAM_END   0x2001FFFF

NXT_SECTION_SYSCALL
bool nxt_syscall_security_check_permission(
        const nxt_syscall_entry_t *sys_entry)
{
    nxt_tcb_t *current_tcb;

    /* Invalid policy entry */
    if(sys_entry == NULL) {
        return false;
    }

    /* Get current task */
    current_tcb = nxt_scheduler_get_current();

    /* No task running */
    if(current_tcb == NULL) {
        if(sys_entry->flags & NXT_SYSCALL_FLAG_BOOTSTRAP) {
            return true;
        }

        return false;
    }

    /* Check permission bitmap */
    if((current_tcb->obj_header.permissions &
        sys_entry->permissions)
        ==
        sys_entry->permissions) {
        return true;
    }

    return false;
}

NXT_SECTION_SYSCALL
bool nxt_syscall_security_check_privilege(
        const nxt_syscall_entry_t *sys_entry)
{
    nxt_tcb_t *current_tcb;
    nxt_kernel_state_t state;

    /* Invalid syscall policy entry */
    if(sys_entry == NULL) {
        return false;
    }

    /* Get currently running task */
    current_tcb = nxt_scheduler_get_current();
    state       = nxt_kernel_get_state();

    /* Kernel bootstrap phase
     * Only syscalls explicitly marked for bootstrap are allowed.
     */
    if(state == NXT_KERNEL_INITIALIZED ||
       state == NXT_KERNEL_STARTED) {
        if(current_tcb == NULL)
        {
            /* Only allow kernel privilege operations */
            if(sys_entry->flags & NXT_SYSCALL_FLAG_BOOTSTRAP) {
                return true;
            }

            return false;
        }
    }

    /* Runtime phase */
    if(state == NXT_KERNEL_RUNNING) {
        if(current_tcb == NULL) {
            return false;
        }
        
        if(current_tcb->obj_header.privilege ==
           NXT_PRIV_KERNEL) {
            /*
             * Kernel task can call
             * kernel services
             */
            return true;
        }

        if(current_tcb->obj_header.privilege >= sys_entry->privilege)  {
            return true;
        }
        return false;
    }

    return false;
}

NXT_SECTION_SYSCALL
nxt_kernel_status_t nxt_syscall_validate(
        nxt_syscall_req_t *req,
  const nxt_syscall_entry_t* sys_entry,
        uint32_t exec_return)
{
    if(req == NULL || sys_entry == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    /* Validate object magic */
    if(req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }

    /* Validate ABI version */
    if(req->version != NXT_SYSCALL_VERSION) {
        return NXT_KERNEL_BAD_VERSION;
    }

    /* Validate structure size */
    if(req->size != sizeof(nxt_syscall_req_t)) {
        return NXT_KERNEL_INVALID_SIZE;
    }

    /* Validate syscall ID */
    if(req->id >= NXT_SYSCALL_MAX) {
        return NXT_KERNEL_UNSUPPORTED_SYSCALL;
    }

    if(sys_entry->id != req->id) {
        return NXT_KERNEL_DENIED;
    }

    if (nxt_kernel_get_state() == NXT_KERNEL_RUNNING) {
        /* User tasks should run from PSP */
        if((exec_return & NXT_EXC_RETURN_STACK_PSP) == 0) {
            /* SVC came from MSP. Usually kernel only. */
            return NXT_KERNEL_INVALID_CONTEXT;
        }
    }

    /* Validate caller privilege */
    if(!nxt_syscall_security_check_privilege(sys_entry)) {
        return NXT_KERNEL_PERMISSION_DENIED;
    }

    /* Validate caller capability */
    if(!nxt_syscall_security_check_permission(sys_entry)) {
        return NXT_KERNEL_PERMISSION_DENIED;
    }

    /*
     * Validate memory belongs to task
     */
    // if(!nxt_mpu_user_access_check(req,
    //                               sizeof(nxt_syscall_req_t)))
    // {
    //     return NXT_ERR_MEMORY;
    // }

    return NXT_KERNEL_OK;
}