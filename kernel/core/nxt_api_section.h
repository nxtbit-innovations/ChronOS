/******************************************************************************
 * @file    nxt_api_section.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Compiler attributes for NxtCore code and data placement.
 *
 * @details
 * Defines GNU-style section and inlining attributes used to group user APIs,
 * syscall stubs, privileged kernel code, fast paths, tables, trace constants,
 * and test descriptors. The linker script determines the final placement and
 * protection of these named sections.
 *
 * @note
 * These macros are compiler/linker annotations only; they do not themselves
 * enforce privilege or memory protection.
 *
 * @warning
 * The build's linker script must retain and map every referenced section.
 * These definitions require compiler support for GNU __attribute__ syntax.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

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

/** @brief Places a declaration in the public user-API code section. */
#define NXT_SECTION_USER_API \
    __attribute__((section(".nxt_user_api")))

/** @brief Places a declaration in the user-side syscall-stub code section. */
#define NXT_SECTION_SYSCALL \
    __attribute__((section(".nxt_syscall")))

/** @brief Places a declaration in the privileged kernel code section. */
#define NXT_SECTION_KERNEL \
    __attribute__((section(".nxt_kernel")))

/** @brief Places a declaration in the heap section. */
#define NXT_SECTION_HEAP \
    __attribute__((section(".nxt_heap")))

/** @brief Places a hot-path declaration in the fast-code section. */
#define NXT_SECTION_FAST \
    __attribute__((section(".nxt_fast_code")))

/** @brief Places constant syscall metadata in its dedicated section. */
#define NXT_SECTION_SYSCALL_TABLE \
    __attribute__((section(".nxt_syscall_table")))

/** @brief Places trace-related constants in their dedicated section. */
#define NXT_SECTION_TRACE  \
    __attribute__((section(".nxt_trace")))

/** @brief Places test descriptors in their dedicated section. */
#define NXT_SECTION_TEST  \
    __attribute__((section(".nxt_tests")))
/* ============================================================
 * FORCE INLINE HELPERS (optional)
 * ============================================================
 */
/**
 * @brief Declares a translation-unit-local function that must be inlined.
 * @warning Compilation may fail if the compiler cannot honor always_inline.
 */
#define NXT_FORCE_INLINE static inline __attribute__((always_inline))


#ifndef NXT_NORETURN
#define NXT_NORETURN __attribute__((noreturn))
#endif

#ifdef __cplusplus
}
#endif

#endif /* NXT_API_SECTION_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
