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
 * - Tasks with the same priority are scheduled using
 *   Round-Robin time slicing.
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
 * @param priority Priority value to validate.
 *
 * @return true if valid.
 * @return false if outside the supported range.
 */
#define NXT_PRIORITY_IS_VALID(priority) \
    ((priority) < NXT_MAX_PRIORITY)

#ifdef __cplusplus
}
#endif

#endif /* NXT_PRIORITY_H */