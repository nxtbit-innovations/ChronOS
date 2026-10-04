/**
 * ============================================================================
 * @file    nxt_module_name.h
 * @brief   NxtCore-SRT <Module Name> Public Interface
 * ============================================================================
 *
 * @details
 *
 * This header defines the public interface for the <Module Name>
 * subsystem.
 *
 *
 * Responsibilities:
 *
 *      - Define public APIs
 *      - Define public data types
 *      - Define module configuration options
 *
 *
 * This file does NOT contain:
 *
 *      - Private implementation details
 *      - Static functions
 *      - Internal variables
 *
 *
 * ============================================================================
 */

#ifndef NXT_MODULE_NAME_H
#define NXT_MODULE_NAME_H

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * ============================================================================
 * Includes
 * ============================================================================
 *
 * Include only required public dependencies.
 *
 */

#include "nxt_types.h"
#include "nxt_error.h"


/*
 * ============================================================================
 * Module Configuration
 * ============================================================================
 *
 * Build time configuration.
 *
 * Usually defined in:
 *
 *      nxt_config.h
 *
 */

#ifndef NXT_CONFIG_MODULE_NAME_ENABLE
#define NXT_CONFIG_MODULE_NAME_ENABLE     1
#endif


/*
 * ============================================================================
 * Module Constants
 * ============================================================================
 */
/**
 * Module version.
 */
#define NXT_MODULE_NAME_VERSION_MAJOR     1

#define NXT_MODULE_NAME_VERSION_MINOR     0

/*
 * ============================================================================
 * Public Enumerations
 * ============================================================================
 */

/**
 * @brief Module state.
 */
typedef enum
{

    NXT_MODULE_NAME_UNINITIALIZED = 0,

    NXT_MODULE_NAME_INITIALIZED,

    NXT_MODULE_NAME_RUNNING,

    NXT_MODULE_NAME_STOPPED


} nxt_module_name_state_t;

/*
 * ============================================================================
 * Public Data Types
 * ============================================================================
 */
/**
 * @brief Module configuration structure.
 *
 */
typedef struct
{

    uint32_t option;


    uint32_t flags;


} nxt_module_name_config_t;


/*
 * ============================================================================
 * Public API
 * ============================================================================
 */
/**
 * @brief Initialize module.
 *
 * @param config
 *        Module configuration.
 *
 * @return
 *        Kernel status code.
 *
 */
nxt_status_t
nxt_module_name_init(
        const nxt_module_name_config_t *config
);


/**
 * @brief Start module.
 *
 * @return
 *        Kernel status code.
 *
 */
nxt_status_t
nxt_module_name_start(void);


/**
 * @brief Get module state.
 *
 * @return
 *        Current module state.
 *
 */
nxt_module_name_state_t
nxt_module_name_get_state(void);


#ifdef __cplusplus
}
#endif

#endif /* NXT_MODULE_NAME_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
