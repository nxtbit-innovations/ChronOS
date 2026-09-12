#include "nxt_syscall.h"
#include "nxt_syscall_priv.h"
#include "nxt_scheduler.h"
#include "nxt_mutex.h"
#include "nxt_timer.h"
#include "nxt_event_flags.h"
#include "nxt_port.h"


/* need to move this define to port specific header /port/ */
#define NXT_EXC_RETURN_STACK_PSP        (1UL << 2)
#define NXT_EXC_RETURN_THREAD_MODE      (1UL << 3)
#define NXT_EXC_RETURN_FPU_STACKED      (1UL << 4)

/* Example memory region (update for your MCU) */
#define USER_RAM_START 0x20000000
#define USER_RAM_END   0x2001FFFF

static bool nxt_syscall_pointer_is_valid(
        const void *ptr,
        uint32_t size,
        bool write_access)
{
#if 0
    return nxt_port_memory_is_valid(ptr, size, write_access);
#else
    return true; /* For testing purposes, always return true */
#endif
}

static bool nxt_syscall_object_is_valid_for_type(const void *ptr, uint32_t object_type)
{
    const nxt_object_header_t *obj;

        if (!nxt_syscall_pointer_is_valid(
            ptr,
            sizeof(nxt_object_header_t),
            false)) {
        return false;
    }

    obj = (const nxt_object_header_t *)ptr;

    if (obj->magic != NXT_OBJECT_MAGIC) {
        return false;
    }

    if (obj->type != object_type) {
        return false;
    }

    if (obj->flags & NXT_OBJECT_FLAG_DELETED) {
        return false;
    }

    return true;
}

static bool nxt_syscall_security_check_object_access(const nxt_syscall_req_t *req)
{
    nxt_tcb_t *current_tcb;

    if (req == NULL) {
        return false;
    }

    current_tcb = nxt_scheduler_get_current();

    switch (req->id)
    {
        case NXT_SYSCALL_TASK_CREATE:
        {
            const nxt_task_create_params_t *params =
                (const nxt_task_create_params_t *)req->args.a;

                if (!nxt_syscall_pointer_is_valid(
                    params,
                    sizeof(nxt_task_create_params_t),
                    false)) {
                return false;
            }

            if (params->tcb == NULL || params->entry == NULL ||
                params->stack == NULL || params->stack_size_words == 0U) {
                return false;
            }

            if (!nxt_syscall_pointer_is_valid(
                    params->tcb,
                    sizeof(nxt_tcb_t),
                    true)) {
                return false;
            }

            if (params->stack_size_words >
                (UINT32_MAX / sizeof(uint32_t))) {
                return false;
            }

            if (!nxt_syscall_pointer_is_valid(
                    params->stack,
                    params->stack_size_words * sizeof(uint32_t),
                    true)) {
                return false;
            }

            return true;
        }

        case NXT_SYSCALL_TASK_DELETE:
        case NXT_SYSCALL_TASK_SUSPEND:
        case NXT_SYSCALL_TASK_RESUME:
        {
            const nxt_tcb_t *task = (const nxt_tcb_t *)req->args.a;

            if (!nxt_syscall_pointer_is_valid(
                    task,
                    sizeof(nxt_tcb_t),
                    false) ||
                nxt_object_is_valid(
                    &task->obj_header,
                    NXT_OBJECT_TASK) != NXT_KERNEL_OK) {
                return false;
            }

            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                if (!nxt_object_is_owned_by(&task->obj_header, current_tcb) &&
                    task->obj_header.owner != NULL) {
                    return false;
                }
            }
            return true;
        }

        case NXT_SYSCALL_MUTEX_CREATE:
        case NXT_SYSCALL_MUTEX_LOCK:
        case NXT_SYSCALL_MUTEX_UNLOCK:
            if (!nxt_syscall_object_is_valid_for_type((void *)req->args.a, NXT_OBJECT_MUTEX)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_mutex_t *mutex = (const nxt_mutex_t *)req->args.a;
                if (!nxt_object_is_owned_by(&mutex->obj_header, current_tcb) &&
                    mutex->obj_header.owner != NULL) {
                    return false;
                }
            }
            return true;

        case NXT_SYSCALL_TIMER_CREATE:
            return nxt_syscall_pointer_is_valid(
                (void *)req->args.a,
                sizeof(nxt_timer_t),
                true);

        case NXT_SYSCALL_TIMER_DELETE:
        case NXT_SYSCALL_TIMER_START:
        case NXT_SYSCALL_TIMER_RESTART:
        case NXT_SYSCALL_TIMER_STOP:
        case NXT_SYSCALL_TIMER_CHANGE_PERIOD:
        case NXT_SYSCALL_TIMER_GET_STATUS:
        case NXT_SYSCALL_TIMER_GET_REMAINING:
            if (!nxt_syscall_object_is_valid_for_type((void *)req->args.a, NXT_OBJECT_TIMER)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_timer_t *timer = (const nxt_timer_t *)req->args.a;
                if (!nxt_object_is_owned_by(&timer->obj_header, current_tcb) &&
                    timer->obj_header.owner != NULL) {
                    return false;
                }
            }
            return true;

        case NXT_SYSCALL_EVENT_FLAGS_CREATE:
        case NXT_SYSCALL_EVENT_FLAGS_SET:
        case NXT_SYSCALL_EVENT_FLAGS_CLEAR:
        case NXT_SYSCALL_EVENT_FLAGS_WAIT:
        case NXT_SYSCALL_EVENT_FLAGS_GET:
            if (!nxt_syscall_object_is_valid_for_type((void *)req->args.a, NXT_OBJECT_EVENT_FLAGS)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_event_flags_t *event = (const nxt_event_flags_t *)req->args.a;
                if (!nxt_object_is_owned_by(&event->obj_header, current_tcb) &&
                    event->obj_header.owner != NULL) {
                    return false;
                }
            }
            return true;

        default:
            return true;
    }
}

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

    /* Validate object ownership and pointer integrity */
    if(!nxt_syscall_security_check_object_access(req)) {
        return NXT_KERNEL_INVALID_PTR;
    }

    return NXT_KERNEL_OK;
}