/******************************************************************************
 * @file    nxt_<module>.h
 * @author  NxtCore-SRT
 * @brief   <Short description of the module>.
 *
 * This header provides:
 *   - <Feature 1>
 *   - <Feature 2>
 *   - <Feature 3>
 *
 * Configuration:
 *   - NXT_CONFIG_<FEATURE>
 *   - NXT_CONFIG_<OPTION>
 *
 * Dependencies:
 *   - <dependency>
 *
 * Copyright:
 *   Copyright (c) 2026 NxtCore-SRT
 *
 * License:
 *   <Project license>
 ******************************************************************************/

#ifndef NXT_<MODULE>_H
#define NXT_<MODULE>_H

#ifdef __cplusplus
extern "C" {
#endif


/* ============================================================================
 * Includes
 * ========================================================================== */

#include <stdint.h>
#include <stdbool.h>

#include "nxt_config.h"


/* ============================================================================
 * Configuration / Build Switches
 * ========================================================================== */

/**
 * @brief Enable/disable <feature>.
 *
 * This value is normally supplied by nxt_config.h.
 */
#ifndef NXT_CONFIG_<FEATURE>
#define NXT_CONFIG_<FEATURE>    1
#endif


/* ============================================================================
 * Public Macros
 * ========================================================================== */

/**
 * @brief <Description of macro>.
 */
#define NXT_<MODULE>_<MACRO>    <value>

/**
 * @brief <Another macro>.
 */
#define NXT_<MODULE>_<OTHER>     <value>


/* ============================================================================
 * Public Constants
 * ========================================================================== */

/**
 * @brief Maximum number of <objects>.
 */
#define NXT_<MODULE>_MAX_OBJECTS    8U

/**
 * @brief Invalid <object> identifier.
 */
#define NXT_<MODULE>_INVALID_ID     0U


/* ============================================================================
 * Public Types
 * ========================================================================== */

/**
 * @brief <Module> object identifier.
 */
typedef uint32_t nxt_<module>_id_t;


/* ============================================================================
 * Public Enumerations
 * ========================================================================== */

/**
 * @brief <Module> object type.
 */
typedef enum
{
    /**
     * @brief Invalid object type.
     */
    NXT_<MODULE>_TYPE_INVALID = 0,

    /**
     * @brief <First type>.
     */
    NXT_<MODULE>_TYPE_<FIRST>,

    /**
     * @brief <Second type>.
     */
    NXT_<MODULE>_TYPE_<SECOND>,

} nxt_<module>_type_t;


/**
 * @brief <Module> operation/status.
 */
typedef enum
{
    /**
     * @brief Operation completed successfully.
     */
    NXT_<MODULE>_STATUS_OK = 0,

    /**
     * @brief Invalid argument.
     */
    NXT_<MODULE>_STATUS_INVALID,

    /**
     * @brief Operation timed out.
     */
    NXT_<MODULE>_STATUS_TIMEOUT,

    /**
     * @brief Operation could not be completed.
     */
    NXT_<MODULE>_STATUS_ERROR,

} nxt_<module>_status_t;


/* ============================================================================
 * Public Structures
 * ========================================================================== */

/**
 * @brief <Module> configuration.
 *
 * Contains configuration parameters required to initialize
 * a <module> object.
 */
typedef struct
{
    /**
     * @brief <Parameter description>.
     */
    uint32_t <parameter>;

    /**
     * @brief <Parameter description>.
     */
    uint32_t <another_parameter>;

} nxt_<module>_config_t;


/**
 * @brief <Module> object.
 *
 * Represents the runtime state of a <module> instance.
 */
typedef struct
{
    /**
     * @brief Object identifier.
     */
    nxt_<module>_id_t id;

    /**
     * @brief Current object state.
     */
    nxt_<module>_status_t status;

    /**
     * @brief <Field description>.
     */
    uint32_t <field>;

} nxt_<module>_t;


/* ============================================================================
 * Public API
 * ========================================================================== */

/**
 * @brief Initialize a <module> object.
 *
 * Initializes the supplied object using the specified configuration.
 *
 * @param[in] object
 *     Pointer to the object to initialize.
 *
 * @param[in] config
 *     Pointer to the configuration structure.
 *
 * @return
 *     NXT_<MODULE>_STATUS_OK on success.
 *
 * @return
 *     NXT_<MODULE>_STATUS_INVALID if an argument is invalid.
 */
nxt_<module>_status_t
nxt_<module>_init(
    nxt_<module>_t *object,
    const nxt_<module>_config_t *config
);


/**
 * @brief Perform <operation>.
 *
 * @param[in,out] object
 *     Pointer to the <module> object.
 *
 * @return
 *     Operation status.
 */
nxt_<module>_status_t
nxt_<module>_<operation>(
    nxt_<module>_t *object
);


/* ============================================================================
 * Inline API
 * ========================================================================== */

static inline bool
nxt_<module>_is_valid(
    const nxt_<module>_t *object
)
{
    return (object != NULL);
}


/* ============================================================================
 * C++ Compatibility
 * ========================================================================== */

#ifdef __cplusplus
}
#endif

#endif /* NXT_<MODULE>_H */
