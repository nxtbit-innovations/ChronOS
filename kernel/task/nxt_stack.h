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
#define NXT_STACK_PATTERN   (0xA5A5A5A5U)

/* =========================================================
 * STACK STATUS
 * ========================================================= */
typedef enum
{
    NXT_STACK_OK = 0,
    NXT_STACK_OVERFLOW,
    NXT_STACK_INVALID
} nxt_stack_status_t;

/* =========================================================
 * CORE API (FAST PATH)
 * Called by scheduler during context switch
 * ========================================================= */

/**
 * @brief Update stack usage + detect overflow
 * @note MUST be called only from scheduler context switch
 */
nxt_kernel_status_t nxt_stack_update_usage(nxt_tcb_t *tcb);

/**
 * @brief Fast overflow check only (no updates)
 */
nxt_kernel_status_t nxt_stack_check_overflow(nxt_tcb_t *tcb);

/* =========================================================
 * DEBUG API (SLOW PATH)
 * ========================================================= */

/**
 * @brief Calculate stack usage in bytes (debug only)
 */
uint32_t nxt_stack_get_usage(const nxt_tcb_t *tcb);

/**
 * @brief Fill stack with pattern at creation time
 */
void nxt_stack_init_pattern(uint32_t *stack, uint32_t size_words);

/**
 * @brief Validate full stack pattern integrity (debug only)
 */
bool nxt_stack_validate_pattern(const nxt_tcb_t *tcb);

#ifdef __cplusplus
}
#endif

#endif