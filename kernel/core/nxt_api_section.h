/**
 * ============================================================
 * @file    nxt_api_section.h
 * @brief   Memory section placement for RTOS APIs & syscalls
 * ============================================================
 *
 * This file defines memory section attributes used to:
 *  - Separate syscall layer from kernel internals
 *  - Organize API code in flash memory
 *  - Enable future security / memory protection extensions
 *
 * Works with linker script (.ld file)
 * ============================================================
 */

#ifndef NXT_API_SECTION_H
#define NXT_API_SECTION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* ============================================================
 * SECTION DEFINITIONS
 * ============================================================
 */

/*
 * User API section:
 * - Public functions used by application
 * - Lightweight wrappers around syscalls
 */
#define NXT_SECTION_USER_API \
    __attribute__((section(".nxt_user_api")))

/*
 * Syscall stub section:
 * - Runs in user space before SVC
 * - Prepares syscall request structures
 */
#define NXT_SECTION_SYSCALL \
    __attribute__((section(".nxt_syscall")))

/*
 * Kernel API section:
 * - Only accessible in privileged mode
 * - NEVER called directly from user space
 */
#define NXT_SECTION_KERNEL \
    __attribute__((section(".nxt_kernel")))

/*
 * Kernel heap section:
 * - Reserved for dynamic heap storage
 * - Kernel-owned memory
 * - Never directly accessible from user space
 */
#define NXT_SECTION_HEAP \
    __attribute__((section(".nxt_heap")))
    
/*
 * Hot path section (optional optimization)
 * - Scheduler, dispatch, context switch
 */
#define NXT_SECTION_FAST \
    __attribute__((section(".nxt_fast_code")))

/*
 * Constant syscall table section
 */
#define NXT_SECTION_SYSCALL_TABLE \
    __attribute__((section(".nxt_syscall_table")))

/*
 * Constant trace section
 */
#define NXT_SECTION_TRACE  \
    __attribute__((section(".nxt_trace")))

/*
 * Constant test section
 */
#define NXT_SECTION_TEST  \
    __attribute__((section(".nxt_tests")))
/* ============================================================
 * FORCE INLINE HELPERS (optional)
 * ============================================================
 */
#define NXT_FORCE_INLINE static inline __attribute__((always_inline))


#ifdef __cplusplus
}
#endif

#endif /* NXT_API_SECTION_H */