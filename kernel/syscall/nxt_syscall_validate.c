/******************************************************************************
 * @file    nxt_syscall_validate.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Syscall ABI, context, capability, and object-access validation.
 *
 * @details
 * Validates request framing, service identity, process-stack origin while the
 * kernel is running, privilege metadata, permission bits, object type,
 * deletion state, and selected ownership rules before dispatch. These checks
 * protect syscall dispatch only; they do not enforce hardware memory
 * isolation between tasks.
 *
 * @note
 * Bootstrap permission is granted only to entries carrying BOOTSTRAP when no
 * current task exists. All current table entries require USER privilege, so
 * task capability bits are the main per-service runtime gate.
 *
 * @warning
 * Task privilege is not currently applied to Cortex-M CONTROL state, and the
 * MPU is not configured. Do not treat syscall validation as a hardware
 * privilege or memory-isolation boundary.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_syscall.h"
#include "nxt_syscall_priv.h"
#include "nxt_scheduler.h"
#include "nxt_mutex.h"
#include "nxt_timer.h"
#include "nxt_event_flags.h"
#include "nxt_port.h"


/** @brief EXC_RETURN bit selecting the process stack on exception return. */
#define NXT_EXC_RETURN_STACK_PSP        (1UL << 2)
/** @brief EXC_RETURN thread-mode bit; currently unused. */
#define NXT_EXC_RETURN_THREAD_MODE      (1UL << 3)
/** @brief EXC_RETURN floating-point stacking bit; currently unused. */
#define NXT_EXC_RETURN_FPU_STACKED      (1UL << 4)

/*
 * Check that a range is inside the current task stack or bootstrap RAM.
 *
 * Runtime requests must reside on the caller's own stack so kernel writes to
 * deferred syscall results cannot target another task or kernel object.
 *
 * address: Start of the request or parameter range.
 * size: Nonzero range length in bytes.
 *
 * Returns: True if the aligned range lies within the permitted stack or bootstrap RAM.
 */
bool nxt_syscall_stack_contains(const void *address, uint32_t size)
{
    nxt_tcb_t *current_tcb = nxt_scheduler_get_current();
    uintptr_t range_start = (uintptr_t)address;
    uintptr_t range_end;

    if (address == NULL || size == 0U ||
        (range_start & (sizeof(uint32_t) - 1U)) != 0U ||
        size > UINTPTR_MAX - range_start) {
        return false;
    }

    range_end = range_start + size;

    if (current_tcb == NULL) {
        if (nxt_kernel_get_state() == NXT_KERNEL_RUNNING) {
            return false;
        }

        return nxt_port_memory_is_valid(address, size, true);
    }

    if (current_tcb->stack_base == NULL || current_tcb->stack_size == 0U) {
        return false;
    }

    uintptr_t stack_start = (uintptr_t)current_tcb->stack_base;
    if (current_tcb->stack_size >
        (UINTPTR_MAX - stack_start) / sizeof(uint32_t)) {
        return false;
    }

    uintptr_t stack_end =
        stack_start + ((uintptr_t)current_tcb->stack_size * sizeof(uint32_t));

    return range_start >= stack_start && range_end <= stack_end;
}

/**
 * @brief Check a pointer range against the configured platform memory map.
 * @param[in] ptr Pointer to inspect.
 * @param[in] size memory size.
 * @param[in] write_access write access flag.
 * @retval true The full range is in a readable or writable mapped region.
 * @retval false The pointer is null, overflows, or lies outside mapped memory.
 * @warning This does not establish address accessibility or object extent.
 */
static bool nxt_syscall_pointer_is_valid(
        const void *ptr,
        uint32_t size,
        bool write_access)
{
    return ptr != NULL && size != 0U &&
           size <= UINTPTR_MAX - (uintptr_t)ptr &&
           nxt_port_memory_is_valid(ptr, size, write_access);
}

/**
 * @brief Check common object identity fields for an expected type.
 * @param[in] ptr Candidate object whose first member is nxt_object_header_t.
 * @param[in] object_type Required nxt_object_type_t numeric value.
 * @param[in] object_size Full object extent to validate in bytes.
 * @param[in] write_access Whether the object will be modified.
 * @retval true Magic and type match and the deleted flag is clear.
 * @retval false Pointer shape or object identity validation failed.
 * @warning The object header is read only after the full range is validated.
 */
static bool nxt_syscall_object_is_valid_for_type(
    const void *ptr,
    uint32_t object_type,
    uint32_t object_size,
    bool write_access)
{
    const nxt_object_header_t *obj;

    if ((uintptr_t)ptr % _Alignof(nxt_object_header_t) != 0U ||
        !nxt_syscall_pointer_is_valid(
            ptr,
            object_size,
            write_access)) {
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

/**
 * @brief Validate service-specific pointers, object types, and ownership.
 * @param[in] req ABI-valid request to inspect.
 * @retval true Implemented access checks permit the request.
 * @retval false A required pointer/object check or ownership check failed.
 * @note Non-kernel tasks must own each object or receive an explicit shared
 *       access grant.
 * Services without a switch case receive no object-access validation.
 * @note Create requests validate writable storage before initialization.
 */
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
            uintptr_t entry_address;

            if ((uintptr_t)params % _Alignof(nxt_task_create_params_t) != 0U ||
                !nxt_syscall_pointer_is_valid(
                    params,
                    sizeof(nxt_task_create_params_t),
                    false)) {
                return false;
            }

            if (params->tcb == NULL || params->entry == NULL ||
                params->stack == NULL || params->stack_size_words == 0U ||
                (uintptr_t)params->tcb % _Alignof(nxt_tcb_t) != 0U ||
                (uintptr_t)params->stack % sizeof(uint32_t) != 0U) {
                return false;
            }

            entry_address = (uintptr_t)params->entry & ~(uintptr_t)1U;
            if (!nxt_port_code_is_valid(
                    (const void *)entry_address,
                    sizeof(uint16_t))) {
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

            if (params->name != NULL &&
                !nxt_syscall_pointer_is_valid(
                    params->name,
                    NXT_OBJECT_NAME_MAX_LEN,
                    false)) {
                return false;
            }

            return true;
        }

        case NXT_SYSCALL_TASK_DESTROY:
        case NXT_SYSCALL_TASK_SUSPEND:
        case NXT_SYSCALL_TASK_RESUME:
        {
            const nxt_tcb_t *task = (const nxt_tcb_t *)req->args.a;

            if ((uintptr_t)task % _Alignof(nxt_tcb_t) != 0U ||
                !nxt_syscall_pointer_is_valid(
                    task,
                    sizeof(nxt_tcb_t),
                    true) ||
                nxt_object_is_valid(
                    &task->obj_header,
                    NXT_OBJECT_TASK) != NXT_KERNEL_OK) {
                return false;
            }

            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                bool is_self_suspend =
                    req->id == NXT_SYSCALL_TASK_SUSPEND &&
                    task == current_tcb;

                if (!is_self_suspend &&
                    !nxt_object_is_owned_by(&task->obj_header, current_tcb)) {
                    return false;
                }
            }
            return true;
        }

        case NXT_SYSCALL_MUTEX_LOCK:
        case NXT_SYSCALL_MUTEX_UNLOCK:
            if (!nxt_syscall_object_is_valid_for_type(
                    (void *)req->args.a,
                    NXT_OBJECT_MUTEX,
                    sizeof(nxt_mutex_t),
                    true)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_mutex_t *mutex = (const nxt_mutex_t *)req->args.a;
                if (!nxt_object_is_owned_by(&mutex->obj_header, current_tcb)) {
                    return false;
                }
            }
            return true;

        case NXT_SYSCALL_MUTEX_CREATE:
            return (uintptr_t)req->args.a % _Alignof(nxt_mutex_t) == 0U &&
                   nxt_syscall_pointer_is_valid(
                       (void *)req->args.a, sizeof(nxt_mutex_t), true);

        case NXT_SYSCALL_TIMER_CREATE:
        {
            const nxt_timer_create_params_t *params =
                (const nxt_timer_create_params_t *)req->args.a;
            uintptr_t callback_address;

            if ((uintptr_t)params % _Alignof(nxt_timer_create_params_t) != 0U ||
                !nxt_syscall_pointer_is_valid(
                    params,
                    sizeof(nxt_timer_create_params_t),
                    false) ||
                params->timer == NULL ||
                params->callback == NULL ||
                !nxt_syscall_pointer_is_valid(
                    params->timer,
                    sizeof(nxt_timer_t),
                    true) ||
                (uintptr_t)params->timer % _Alignof(nxt_timer_t) != 0U) {
                return false;
            }

            callback_address =
                (uintptr_t)params->callback & ~(uintptr_t)1U;
            return nxt_port_code_is_valid(
                (const void *)callback_address,
                sizeof(uint16_t));
        }

        case NXT_SYSCALL_TIMER_DESTROY:
        case NXT_SYSCALL_TIMER_START:
        case NXT_SYSCALL_TIMER_RESTART:
        case NXT_SYSCALL_TIMER_STOP:
        case NXT_SYSCALL_TIMER_CHANGE_PERIOD:
        case NXT_SYSCALL_TIMER_GET_STATUS:
        case NXT_SYSCALL_TIMER_GET_REMAINING:
            if (!nxt_syscall_object_is_valid_for_type(
                    (void *)req->args.a,
                    NXT_OBJECT_TIMER,
                    sizeof(nxt_timer_t),
                    true)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_timer_t *timer = (const nxt_timer_t *)req->args.a;
                if (!nxt_object_is_owned_by(&timer->obj_header, current_tcb)) {
                    return false;
                }
            }
            return true;

        case NXT_SYSCALL_EVENT_FLAGS_CREATE:
            return (uintptr_t)req->args.a % _Alignof(nxt_event_flags_t) == 0U &&
                   nxt_syscall_pointer_is_valid(
                       (void *)req->args.a, sizeof(nxt_event_flags_t), true);

        case NXT_SYSCALL_EVENT_FLAGS_DESTROY:
        case NXT_SYSCALL_EVENT_FLAGS_SET:
        case NXT_SYSCALL_EVENT_FLAGS_CLEAR:
        case NXT_SYSCALL_EVENT_FLAGS_WAIT:
        case NXT_SYSCALL_EVENT_FLAGS_GET:
            if (!nxt_syscall_object_is_valid_for_type(
                    (void *)req->args.a,
                    NXT_OBJECT_EVENT_FLAGS,
                    sizeof(nxt_event_flags_t),
                    true)) {
                return false;
            }
            if ((current_tcb != NULL) &&
                (current_tcb->obj_header.privilege != NXT_PRIV_KERNEL))
            {
                const nxt_event_flags_t *event = (const nxt_event_flags_t *)req->args.a;
                if (!nxt_object_is_owned_by(&event->obj_header, current_tcb)) {
                    return false;
                }
            }
            return true;

        default:
            return true;
    }
}

/**
 * @brief Check the current task's capability bitmap.
 * @param[in] sys_entry Policy entry for the requested service.
 * @retval true All required bits are present, or bootstrap use is permitted.
 * @retval false Entry is NULL, no runtime/bootstrap caller is valid, or a
 * required capability bit is absent.
 */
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

/**
 * @brief Check caller privilege against kernel lifecycle and entry policy.
 * @param[in] sys_entry Policy entry for the requested service.
 * @retval true Bootstrap policy or runtime privilege permits the call.
 * @retval false Kernel state, caller presence, or privilege rejects the call.
 * @note During runtime, kernel tasks bypass the minimum-level comparison.
 */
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

/*
 * @brief Apply all implemented gates before privileged service dispatch.
 *
 * @param[in] req Request received through stacked R0.
 * @param[in] sys_entry Table entry selected for req->id.
 * @param[in] exec_return ARM exception-return token from the SVC entry stub.
 *
 * @retval NXT_KERNEL_OK All checks passed.
 * @retval NXT_KERNEL_NULL_PTR A required pointer is NULL.
 * @retval NXT_KERNEL_BAD_MAGIC Request signature is invalid.
 * @retval NXT_KERNEL_BAD_VERSION ABI versions differ.
 * @retval NXT_KERNEL_INVALID_SIZE Request sizes differ.
 * @retval NXT_KERNEL_UNSUPPORTED_SYSCALL Request ID is out of range.
 * @retval NXT_KERNEL_DENIED Table entry and request IDs differ.
 * @retval NXT_KERNEL_INVALID_CONTEXT A runtime SVC did not originate from PSP.
 * @retval NXT_KERNEL_PERMISSION_DENIED Privilege or capability validation failed.
 * @retval NXT_KERNEL_INVALID_PTR Service-specific access validation failed.
 */
NXT_SECTION_SYSCALL
nxt_kernel_status_t nxt_syscall_validate(
        nxt_syscall_req_t *req,
  const nxt_syscall_entry_t* sys_entry,
        uint32_t exec_return)
{
    if (req == NULL) {
        return NXT_KERNEL_NULL_PTR;
    }

    if (!nxt_syscall_stack_contains(req, sizeof(*req))) {
        return NXT_KERNEL_INVALID_PTR;
    }

    if (sys_entry == NULL) {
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

    nxt_tcb_t *caller = nxt_scheduler_get_current();
    if (caller != NULL && caller->obj_header.privilege != NXT_PRIV_KERNEL &&
        ((sys_entry->flags & NXT_SYSCALL_FLAG_USER_CALLABLE) == 0U ||
         (sys_entry->flags & NXT_SYSCALL_FLAG_KERNEL_ONLY) != 0U)) {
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

/*
 * Validate request framing and eligibility for direct ISR dispatch.
 *
 * req: Request in validated writable storage.
 * entry: Descriptor selected by service ID.
 *
 * Returns: Kernel validation status.
 */
NXT_SECTION_KERNEL
nxt_kernel_status_t nxt_syscall_validate_isr(
    const nxt_syscall_req_t *req,
    const nxt_syscall_entry_t *entry
)
{
    if (req->magic != NXT_SYSCALL_MAGIC) {
        return NXT_KERNEL_BAD_MAGIC;
    }
    if (req->version != NXT_SYSCALL_VERSION) {
        return NXT_KERNEL_BAD_VERSION;
    }
    if (req->size != sizeof(*req)) {
        return NXT_KERNEL_INVALID_SIZE;
    }
    if (entry == NULL || entry->id != req->id) {
        return NXT_KERNEL_UNSUPPORTED_SYSCALL;
    }
    if ((entry->flags & NXT_SYSCALL_FLAG_ISR_CALLABLE) == 0U ||
        nxt_kernel_get_state() != NXT_KERNEL_RUNNING) {
        return NXT_KERNEL_INVALID_CONTEXT;
    }
    if (req->state != NXT_SYSCALL_STATE_DONE) {
        return NXT_KERNEL_INVALID_PARAM;
    }
    if ((entry->id == NXT_SYSCALL_SEMAPHORE_TAKE &&
         req->args.b != NXT_NO_WAIT) ||
        (entry->id == NXT_SYSCALL_QUEUE_SEND &&
         req->args.c != NXT_NO_WAIT)) {
        return NXT_KERNEL_UNSUPPORTED_OP;
    }

    return NXT_KERNEL_OK;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
