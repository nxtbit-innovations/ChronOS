/******************************************************************************
 * @file    nxt_priority.h
 * @author  NxtCore-SRT
 * @date    2026-09-26
 * @version 1.0.0
 * @brief   Task-priority types, named levels, and validation helper.
 *
 * @details
 * Higher numeric values represent higher scheduling priority. Equal-priority
 * scheduling behavior is selected by the configured scheduler policy.
 *
 * @note
 * The named levels span 0 through 7, while actual validity is determined by
 * NXT_MAX_PRIORITY from the scheduler configuration.
 *
 * @warning
 * NXT_PRIORITY_IS_VALID() evaluates its argument once but requires
 * NXT_MAX_PRIORITY to be visible at the expansion site.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PRIORITY_H
#define NXT_PRIORITY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* =========================================================
 * NXT RTOS TASK PRIORITY DEFINITIONS
 * =========================================================
 *
 * This file defines the scheduling priority levels used by
 * the NXT RTOS scheduler.
 *
 * Priority Rules
 * --------------
 * - Higher numerical values represent higher priorities.
 * - Lower numerical values represent lower priorities.
 * - Equal-priority scheduling depends on the configured policy.
 *
 * Priority Range
 * --------------
 *      Priority 0 : Lowest
 *      Priority 7 : Highest
 *
 * Applications may use the predefined priority levels or
 * specify any value within the valid priority range.
 * =========================================================
 */

/**
 * @brief Task priority type.
 */
typedef uint8_t nxt_priority_t;


/**
 * @brief Predefined task priority levels.
 */
typedef enum
{
    /** Lowest possible priority. */
    NXT_PRIORITY_LOWEST  = 0,

    /** Very low priority task. */
    NXT_PRIORITY_LOW     = 1,

    /** Below normal priority. */
    NXT_PRIORITY_BELOW_NORMAL = 2,

    /** Normal application priority. */
    NXT_PRIORITY_NORMAL  = 3,

    /** Above normal priority. */
    NXT_PRIORITY_ABOVE_NORMAL = 4,

    /** High priority task. */
    NXT_PRIORITY_HIGH    = 5,

    /** Very high priority task. */
    NXT_PRIORITY_HIGHEST = 6,

    /** Reserved for time-critical / system tasks. */
    NXT_PRIORITY_REALTIME = 7

} nxt_priority_level_t;

/**
 * @brief Returns true if the priority value is valid.
 *
 * @param[in] priority Priority value to validate.
 *
 * @retval true @p priority is below NXT_MAX_PRIORITY.
 * @retval false @p priority is outside the configured range.
 */
#define NXT_PRIORITY_IS_VALID(priority) \
    ((priority) < NXT_MAX_PRIORITY)

#ifdef __cplusplus
}
#endif

#endif /* NXT_PRIORITY_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
