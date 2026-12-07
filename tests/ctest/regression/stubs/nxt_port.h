/******************************************************************************
 * @file    nxt_port.h
 * @author  NxtCore-SRT
 * @date    2026-12-06
 * @version 1.0.0
 * @brief   Host port test declarations.
 *
 * @details
 * Declares the simulated context and memory validation hooks.
 *
 * @note
 * This header is used only by the host regression target.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_HOST_PORT_H
#define NXT_HOST_PORT_H

/*==============================================================================
 *                                   INCLUDES
 *============================================================================*/

#include <stdbool.h>
#include <stdint.h>

/*==============================================================================
 *                          HOST PORT DECLARATIONS
 *============================================================================*/

void nxt_port_init(void);
uint32_t nxt_port_get_interrupt_mask(void);
void nxt_port_syscall(uint32_t svc_number, void *request);
uint32_t nxt_port_enter_critical(void);
void nxt_port_exit_critical(uint32_t state);
bool nxt_port_is_in_isr(void);
bool nxt_port_memory_is_valid(const void *, uint32_t, bool);
#endif /* Host regression definitions. */

/*==============================================================================
 *                                 END OF FILE
 *============================================================================*/
