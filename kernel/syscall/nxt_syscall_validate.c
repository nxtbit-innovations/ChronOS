#include "nxt_syscall.h"

/* Example memory region (update for your MCU) */
#define USER_RAM_START 0x20000000
#define USER_RAM_END   0x2001FFFF

static int is_valid_ptr(void *p)
{
    uintptr_t addr = (uintptr_t)p;

    return (addr >= USER_RAM_START && addr <= USER_RAM_END);
}

int nxt_syscall_validate(nxt_syscall_req_t *req)
{
    if (req == 0)
        return -1;

    /* Validate syscall ID */
    if (req->id >= SYS_MAX)
        return -2;

    /* Optional: validate pointer arguments later */
    /* Example if arg0 is pointer:
       if (!is_valid_ptr((void*)req->arg0)) return -3;
    */

    return 0;
}