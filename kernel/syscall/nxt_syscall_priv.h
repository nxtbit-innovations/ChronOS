#ifndef NXT_SYSCALL_PRIV_H
#define NXT_SYSCALL_PRIV_H


#include "nxt_kernel.h"
#include "nxt_kernel_status.h"
#include "nxt_api_section.h"

/* =========================================================
 * SYSCALL FUNCTION TYPE
 * =========================================================
 * All syscalls follow this unified signature.
 * They receive a request pointer and return a status/value.
 */
typedef nxt_kernel_status_t (*nxt_syscall_fn_t)(nxt_syscall_req_t *req);

/* =========================================================
 * SYSCALL TABLE ENTRY
 * ========================================================= */
typedef struct
{
    uint32_t         id;              /* Syscall identifier */
    nxt_syscall_fn_t handler;         /* Kernel implementation */
    uint32_t         privilege;       /* Security policy */
    uint32_t         permissions;     /* Permission flags */
    uint32_t         arg_count;       /* Argument validation */
    uint32_t         flags;           /* Callable flags */
} nxt_syscall_entry_t;


/*
 * =========================================================
 * PRIVATE SYSCALL TABLE ACCESS
 * =========================================================
 */
const nxt_syscall_entry_t *
nxt_syscall_get_entry(uint32_t id);

/*
 * =========================================================
 * SYSCALL VALIDATION
 * =========================================================
 */
nxt_kernel_status_t nxt_syscall_validate(
        nxt_syscall_req_t *req,
  const nxt_syscall_entry_t* sys_entry,
        uint32_t exec_return);
#endif