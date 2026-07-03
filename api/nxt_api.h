#ifndef NXT_API_H
#define NXT_API_H

#include <stdint.h>
#include "nxt_api.h"

#include "nxt_syscall_status.h"

nxt_syscall_status_t nxt_test(void);
nxt_syscall_status_t nxt_svc_start_bootstrap(void);
#endif