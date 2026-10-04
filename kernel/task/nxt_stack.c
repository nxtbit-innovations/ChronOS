/******************************************************************************
 * @file    nxt_stack.c
 * @author  NxtCore-SRT
 * @date    2026-09-27
 * @version 1.0.0
 * @brief   Task-stack diagnostic implementation.
 *
 * @details
 * Implements pattern filling, saved-stack-pointer bounds checks, low-water
 * tracking, address-based byte usage, and full-pattern validation.
 *
 * @note
 * The scheduler invokes the fast usage and overflow routines for the outgoing
 * task before requesting the architecture context switch.
 *
 * @warning
 * This implementation assumes 32-bit addresses and trusts most TCB stack
 * metadata. It does not use guard regions, MPU checks, or canaries.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_stack.h"

/* =========================================================
 * INIT STACK PATTERN
 * =========================================================
 * Called at task creation time only
 * Used for watermark-based debugging
 */
/* Fill before initial context construction to expose subsequently used words. */
void nxt_stack_init_pattern(uint32_t *stack, uint32_t size_words)
{
    for (uint32_t i = 0; i < size_words; i++)
    {
        stack[i] = NXT_STACK_PATTERN;
    }
}

/* =========================================================
 * FAST OVERFLOW CHECK
 * ========================================================= */
/* Compare the saved SP against base and the inclusive one-past-end bound. */
nxt_kernel_status_t nxt_stack_check_overflow(nxt_tcb_t *tcb)
{
    uint32_t sp = (uint32_t)tcb->sp;

    uint32_t base = (uint32_t)tcb->stack_base;
    uint32_t end  = (uint32_t)(tcb->stack_base + tcb->stack_size);

    if (sp < base || sp > end)
        return NXT_KERNEL_TASK_STACK_OVERFLOW;

    return NXT_KERNEL_OK;
}

/* =========================================================
 * UPDATE STACK USAGE (FAST PATH)
 * Called inside scheduler context switch
 * ========================================================= */
/* Record the lowest valid saved-SP address observed during task switch-out. */
nxt_kernel_status_t nxt_stack_update_usage(nxt_tcb_t *tcb)
{
    if (!tcb)
        return NXT_KERNEL_INVALID_PARAM;

    uint32_t sp = (uint32_t)tcb->sp;

    uint32_t base = (uint32_t)tcb->stack_base;
    uint32_t end  = (uint32_t)(tcb->stack_base + tcb->stack_size);

    /* -------------------------
     * 1. Overflow detection
     * ------------------------- */
    if (sp < base || sp > end)
    {
        return NXT_KERNEL_TASK_STACK_OVERFLOW;
    }

    /* -------------------------
     * 2. High-water mark update
     * ------------------------- */
    if (tcb->stack_watermark == 0 || sp < tcb->stack_watermark)
    {
        tcb->stack_watermark = sp;
    }

    return NXT_KERNEL_OK;
}

/* =========================================================
 * STACK USAGE CALCULATION (DEBUG ONLY)
 * ========================================================= */
/* Convert the address delta from stack top to watermark directly to bytes. */
uint32_t nxt_stack_get_usage(const nxt_tcb_t *tcb)
{
    if (!tcb)
        return 0;

    uint32_t top    = (uint32_t)(tcb->stack_base + tcb->stack_size);
    uint32_t lowest = tcb->stack_watermark;

    if (lowest == 0)
        return 0;

    return (top - lowest);
}

/* =========================================================
 * STACK PATTERN VALIDATION (DEBUG ONLY)
 * ========================================================= */
/* Require the complete buffer to remain untouched, including context words. */
bool nxt_stack_validate_pattern(const nxt_tcb_t *tcb)
{
    if (!tcb || !tcb->stack_base)
        return false;

    for (uint32_t i = 0; i < tcb->stack_size; i++)
    {
        if (tcb->stack_base[i] != NXT_STACK_PATTERN)
        {
            return false;
        }
    }

    return true;
}

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
