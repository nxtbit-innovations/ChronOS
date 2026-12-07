/******************************************************************************
 * @file    nxt_trace.h
 * @author  NxtCore-SRT
 * @date    2026-12-06
 * @version 1.0.0
 * @brief   Host trace test definitions.
 *
 * @details
 * Disables trace emission while running kernel correctness regressions.
 *
 * @note
 * This header is used only by the host regression target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_HOST_TRACE_H
#define NXT_HOST_TRACE_H
#define NXTRACE_EVENT_SIMPLE(...) ((void)0)
#define NXTRACE_EVENT(...) ((void)0)
#define NXTRACE_EVENT_OBJECT(...) ((void)0)
#define NXTRACE_EVENT_PARAM(...) ((void)0)
#define NXTRACE_OBJECT_SUCCESS(...) ((void)0)
#endif /* Host regression definitions. */

/*==============================================================================
 *                                 END OF FILE
 *============================================================================*/
