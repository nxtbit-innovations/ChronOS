
/******************************************************************************
 * @file    nxt_port_asm.h
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   ARM Cortex-M4 assembly definitions.
 *
 * @details
 * Defines shared constants and structure offsets required by the
 * ARM Cortex-M4 assembly implementation.
 *
 * This header provides system call identifiers, task control block
 * offsets, saved context offsets, exception frame offsets and
 * processor register definitions.
 *
 * It is intended to be included by preprocessed assembly source files
 * and must remain compatible with both the C preprocessor and GNU assembler.
 *
 * @warning
 * Definitions describing C structure layouts must remain synchronized
 * with their corresponding C structures.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PORT_ASM_H
#define NXT_PORT_ASM_H

/* ============================================================================
 * System Call Identifiers
 * ========================================================================== */

/**
 * @brief SVC identifier used to start the first task.
 *
 * @note This operation is reserved for kernel bootstrap.
 */
#define NXT_SVC_START_BOOTSTRAP             0x30

/**
 * @brief SVC identifier used to invoke a system call.
 */
#define NXT_SVC_SYSCALL                     0x31

/* ============================================================================
 * Task Control Block Offsets
 * ========================================================================== */

/**
 * @brief Offset of the saved stack pointer in the task control block.
 *
 * @note The current TCB implementation places the saved stack pointer
 *       as its first member.
 *
 *       Update this definition if the TCB structure layout changes.
 */
#define NXT_PORT_TCB_SP_OFFSET              0

/* ============================================================================
 * Software-Saved Context Offsets
 * ========================================================================== */

/**
 * @brief Offset of the saved R4 register.
 */
#define NXT_PORT_CTX_R4_OFFSET              0

/**
 * @brief Offset of the saved R5 register.
 */
#define NXT_PORT_CTX_R5_OFFSET              4

/**
 * @brief Offset of the saved R6 register.
 */
#define NXT_PORT_CTX_R6_OFFSET              8

/**
 * @brief Offset of the saved R7 register.
 */
#define NXT_PORT_CTX_R7_OFFSET              12

/**
 * @brief Offset of the saved R8 register.
 */
#define NXT_PORT_CTX_R8_OFFSET              16

/**
 * @brief Offset of the saved R9 register.
 */
#define NXT_PORT_CTX_R9_OFFSET              20

/**
 * @brief Offset of the saved R10 register.
 */
#define NXT_PORT_CTX_R10_OFFSET             24

/**
 * @brief Offset of the saved R11 register.
 */
#define NXT_PORT_CTX_R11_OFFSET             28

/**
 * @brief Size of the software-saved integer context in bytes.
 */
#define NXT_PORT_CTX_INTEGER_SIZE           32

/* ============================================================================
 * Hardware Exception Frame Offsets
 * ========================================================================== */

/**
 * @brief Offset of R0 in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_R0_OFFSET         0

/**
 * @brief Offset of R1 in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_R1_OFFSET         4

/**
 * @brief Offset of R2 in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_R2_OFFSET         8

/**
 * @brief Offset of R3 in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_R3_OFFSET         12

/**
 * @brief Offset of R12 in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_R12_OFFSET        16

/**
 * @brief Offset of LR in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_LR_OFFSET         20

/**
 * @brief Offset of PC in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_PC_OFFSET         24

/**
 * @brief Offset of xPSR in the basic hardware exception frame.
 */
#define NXT_PORT_HW_FRAME_XPSR_OFFSET       28

/**
 * @brief Size of the basic hardware exception frame in bytes.
 */
#define NXT_PORT_HW_FRAME_BASIC_SIZE        32

/* ============================================================================
 * Processor Register Definitions
 * ========================================================================== */

/**
 * @brief CONTROL register bit selecting unprivileged Thread mode.
 */
#define NXT_PORT_CONTROL_NPRIV              0x01

/**
 * @brief CONTROL register bit selecting PSP for Thread mode.
 */
#define NXT_PORT_CONTROL_SPSEL              0x02

/**
 * @brief CONTROL register bit indicating active floating-point context.
 */
#define NXT_PORT_CONTROL_FPCA               0x04

/**
 * @brief EXC_RETURN bit identifying the stack pointer used by the exception.
 *
 * @details
 * A cleared bit selects MSP.
 * A set bit selects PSP.
 */
#define NXT_PORT_EXC_RETURN_STACK_PSP       0x04

/**
 * @brief EXC_RETURN bit identifying the return execution mode.
 *
 * @details
 * A cleared bit selects Handler mode.
 * A set bit selects Thread mode.
 */
#define NXT_PORT_EXC_RETURN_THREAD_MODE     0x08

/**
 * @brief EXC_RETURN bit identifying the exception frame format.
 *
 * @details
 * A set bit indicates a basic exception frame.
 * A cleared bit indicates an extended floating-point exception frame.
 */
#define NXT_PORT_EXC_RETURN_BASIC_FRAME     0x10

/* ============================================================================
 * Exception Return Values
 * ========================================================================== */

/**
 * @brief Exception return to privileged Thread mode using PSP.
 *
 * @note Selects a basic integer exception frame.
 */
#define NXT_PORT_EXC_RETURN_THREAD_PSP      0xFFFFFFFD

/**
 * @brief Exception return to privileged Thread mode using MSP.
 */
#define NXT_PORT_EXC_RETURN_THREAD_MSP      0xFFFFFFF9

/**
 * @brief Exception return to Handler mode using MSP.
 */
#define NXT_PORT_EXC_RETURN_HANDLER_MSP     0xFFFFFFF1

/* ============================================================================
 * Initial Task Context
 * ========================================================================== */

/**
 * @brief Initial xPSR value for a newly created task.
 *
 * @note The Thumb-state bit must be set.
 */
#define NXT_PORT_INITIAL_XPSR               0x01000000

/**
 * @brief Initial CONTROL register value for a privileged task using PSP.
 */
#define NXT_PORT_INITIAL_CONTROL            0x02

/**
 * @brief Number of words in the initial basic task context.
 *
 * @details
 * Includes eight software-saved registers, EXC_RETURN and eight hardware
 * exception-frame registers.
 */
#define NXT_PORT_INITIAL_CONTEXT_WORDS      17

/**
 * @brief Size of the initial basic task context in bytes.
 */
#define NXT_PORT_INITIAL_CONTEXT_SIZE      (NXT_PORT_INITIAL_CONTEXT_WORDS * 4)

#endif /* NXT_PORT_ASM_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
