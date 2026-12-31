/******************************************************************************
 * @file    nxt_stack.h
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Task-stack fill, bounds, and usage diagnostics.
 *
 * @details
 * Provides a stack fill pattern, fast saved-SP bounds checks used during
 * scheduling, watermark tracking, approximate byte usage, and a whole-buffer
 * pattern diagnostic.
 *
 * @note
 * Stack sizes are expressed in 32-bit words; saved pointers and watermarks are
 * represented as 32-bit addresses for the Cortex-M target.
 *
 * @warning
 * A bottom-of-stack canary detects some overflows after they occur; it is not
 * a hardware guard region and cannot prevent adjacent-memory corruption.
 * These APIs are not synchronized against context switching.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_STACK_H
#define NXT_STACK_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "nxt_kernel.h"
#include "nxt_tcb.h"

/* =========================================================
 * STACK PROTECTION PATTERN
 * ========================================================= */
/** @brief Fill value written to unused task-stack words before frame creation. */
#define NXT_STACK_PATTERN   (0xA5A5A5A5U)
/** @brief Bottom-of-stack marker checked during each task context switch. */
#define NXT_STACK_GUARD     (0x4E585447U)

/* =========================================================
 * STACK STATUS
 * ========================================================= */
/**
 * @brief Stack-specific status values reserved for diagnostic interfaces.
 * @note Current functions return nxt_kernel_status_t or scalar/boolean values;
 * this type is not used by the implementation.
 */
typedef enum
{
    NXT_STACK_OK = 0, /**< Stack diagnostics succeeded. */
    NXT_STACK_OVERFLOW, /**< Saved SP lies outside configured bounds. */
    NXT_STACK_INVALID /**< Stack metadata is invalid. */
} nxt_stack_status_t;

/* =========================================================
 * CORE API (FAST PATH)
 * Called by scheduler during context switch
 * ========================================================= */

/**
 * @brief Validate the saved SP and update its low-water address.
 * @param[in,out] tcb Task whose saved stack pointer is being switched out.
 * @retval NXT_KERNEL_OK Saved SP is within inclusive configured bounds.
 * @retval NXT_KERNEL_INVALID_PARAM @p tcb is NULL.
 * @retval NXT_KERNEL_TASK_STACK_OVERFLOW The canary is corrupt or saved SP is
 * outside the usable stack range.
 * @note Called by the scheduler during a context switch. A saved SP equal to
 * the one-past-end address is accepted.
 * @warning stack_base is not checked for NULL and stack_size is trusted.
 */
nxt_kernel_status_t nxt_stack_update_usage(nxt_tcb_t *tcb);

/**
 * @brief Check whether the saved SP is inside configured stack bounds.
 * @param[in] tcb Task to inspect.
 * @retval NXT_KERNEL_OK Saved SP is within inclusive configured bounds.
 * @retval NXT_KERNEL_TASK_STACK_OVERFLOW The canary is corrupt or saved SP is
 * outside the usable stack range.
 * @retval NXT_KERNEL_INVALID_PARAM @p tcb or its stack metadata is invalid.
 */
nxt_kernel_status_t nxt_stack_check_overflow(nxt_tcb_t *tcb);

/* =========================================================
 * DEBUG API (SLOW PATH)
 * ========================================================= */

/**
 * @brief Calculate saved-SP stack usage in bytes.
 * @param[in] tcb Task to inspect.
 * @return Difference between the one-past-end address and the recorded lowest
 * SP, or 0U for a NULL TCB or an uninitialized watermark.
 * @warning The calculation trusts stack_base, stack_size, and watermark and can
 * underflow when those fields are inconsistent.
 */
uint32_t nxt_stack_get_usage(const nxt_tcb_t *tcb);

/**
 * @brief Fill caller-owned stack storage and install the bottom canary.
 * @param[out] stack Stack array to fill.
 * @param[in] size_words Number of 32-bit words to write.
 * @warning A nonzero @p size_words requires a valid writable @p stack pointer;
 * no argument validation is performed.
 */
void nxt_stack_init_pattern(uint32_t *stack, uint32_t size_words);

/**
 * @brief Check whether the stack canary and unused fill words are intact.
 * @param[in] tcb Task whose stack buffer is examined.
 * @retval true The canary is intact and every remaining word retains the fill.
 * @retval false TCB/base is NULL or at least one word differs.
 * @note A normally created task returns false because initial context creation
 * intentionally overwrites pattern words at the top of its stack.
 * @warning This is a full-buffer scan and must not race a running task.
 */
bool nxt_stack_validate_pattern(const nxt_tcb_t *tcb);

#ifdef __cplusplus
}
#endif

#endif

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
