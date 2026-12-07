/******************************************************************************
 * @file    stm32f401xe.h
 * @author  NxtCore-SRT
 * @date    2026-12-06
 * @version 1.0.0
 * @brief   Simulated CPU registers for host tests.
 *
 * @details
 * Defines the DWT and debug registers consumed by CPU accounting.
 *
 * @note
 * This header is used only by the host regression target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_HOST_DEVICE_H
#define NXT_HOST_DEVICE_H

/*==============================================================================
 *                                   INCLUDES
 *============================================================================*/

#include <stdint.h>
/** @brief Simulated DWT registers used by CPU accounting. */
typedef struct
{
    uint32_t CYCCNT;
    uint32_t CTRL;
} host_dwt_t;

/** @brief Simulated debug register used to enable DWT access. */
typedef struct
{
    uint32_t DEMCR;
} host_debug_t;

extern host_dwt_t host_dwt;
extern host_debug_t host_debug;
#define DWT (&host_dwt)
#define CoreDebug (&host_debug)
#define CoreDebug_DEMCR_TRCENA_Msk 1U
#define DWT_CTRL_CYCCNTENA_Msk 1U
#endif /* Host regression definitions. */

/*==============================================================================
 *                                 END OF FILE
 *============================================================================*/
