/******************************************************************************
 * @file    nxt_config_internal.h
 * @author  NxtCore-SRT
 * @date    2026-09-19
 * @version 0.1.0
 * @brief   Internal NxtCore-SRT configuration interface.
 *
 * @details
 * This header provides the internal NxtCore implementation with access to
 * the CONFIG_NXT_* preprocessor symbols generated from the Kconfig tree during
 * CMake configuration.
 *
 * Configuration flow:
 * @code
 * Kconfig and module Kconfig files
 *              |
 *              v
 *           .config
 *              |
 *              v
 * generated kconfig/nxt_config.h
 *              |
 *              v
 *     nxt_config_internal.h
 * @endcode
 *
 * This wrapper intentionally defines no configuration values. The Kconfig
 * sources remain the single source of truth, and Kconfiglib owns generation of
 * nxt_config.h.
 *
 * @note This is an internal header for the kernel and bundled NxtCore modules.
 *       Application code should use public APIs instead of depending directly
 *       on build-time configuration symbols.
 *
 * @warning nxt_config.h is generated in the build tree and must not be edited
 *          manually. Re-run CMake/Kconfig generation after changing .config.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_CONFIG_INTERNAL_H
#define NXT_CONFIG_INTERNAL_H


/*==============================================================================
 *                              INCLUDES
 *============================================================================*/

/**
 * @brief Generated Kconfig preprocessor definitions.
 *
 * The generated header contains CONFIG_NXT_* values selected by the top-level
 * and module Kconfig files. Boolean symbols that are disabled are omitted by
 * Kconfiglib rather than emitted with a zero value.
 */
#include "chronos_config.h"


#endif /* NXT_CONFIG_INTERNAL_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
