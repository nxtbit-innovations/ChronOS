
/******************************************************************************
 * @file    nxt_port_arch.h
 * @author  NxtCore-SRT
 * @date    2026-11-14
 * @version 0.2.0
 * @brief   ARM Cortex-M4 architecture configuration.
 *
 * @details
 * Defines the architecture-specific configuration and capabilities
 * required by the ARM Cortex-M4 processor port.
 *
 * This header provides processor characteristics, stack configuration,
 * execution mode definitions, exception return values and architecture
 * capability information.
 *
 * The definitions are intended for use by the C implementation of the
 * Cortex-M4 port and must remain independent of the target MCU and board.
 *
 * @warning
 * Architecture-specific definitions must remain consistent with the
 * corresponding assembly implementation and compiler configuration.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_PORT_ARCH_H
#define NXT_PORT_ARCH_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * Architecture Identification
 * ========================================================================== */

/**
 * @brief ARM Cortex-M4 architecture identifier.
 */
#define NXT_PORT_ARCH_NAME                  "ARM Cortex-M4"

/**
 * @brief Processor register width in bits.
 */
#define NXT_PORT_CPU_WORD_BITS              32U

/**
 * @brief Processor register width in bytes.
 */
#define NXT_PORT_CPU_WORD_BYTES             4U

/* ============================================================================
 * Processor Configuration
 * ========================================================================== */

/**
 * @brief Required task stack alignment in bytes.
 *
 * @note The ARM procedure call standard requires 8-byte stack alignment
 *       at public interface boundaries.
 */
#define NXT_PORT_STACK_ALIGNMENT            8U

/**
 * @brief Task stack word size in bytes.
 */
#define NXT_PORT_STACK_WORD_SIZE            4U

/**
 * @brief Number of words in the basic hardware exception frame.
 *
 * @details
 * The Cortex-M4 automatically saves the following registers when entering
 * an exception:
 *
 * R0, R1, R2, R3, R12, LR, PC and xPSR.
 */
#define NXT_PORT_HW_FRAME_WORDS             8U

/**
 * @brief Number of words in the software-saved integer context.
 *
 * @details
 * The current context-switch implementation saves registers R4-R11.
 */
#define NXT_PORT_SW_FRAME_WORDS             8U

/**
 * @brief Number of words required for an initial basic task context.
 *
 * @details
 * Includes the software-saved integer context, EXC_RETURN and the hardware
 * exception frame.
 *
 * @note This represents the minimum initial context size, not the
 *       recommended total task stack allocation.
 */
#define NXT_PORT_INITIAL_CONTEXT_WORDS      \
    (NXT_PORT_HW_FRAME_WORDS + NXT_PORT_SW_FRAME_WORDS + 1U)

/**
 * @brief Initial xPSR value for a newly created task.
 *
 * @note Bit 24 must be set to indicate Thumb execution state.
 */
#define NXT_PORT_INITIAL_XPSR               0x01000000UL

/* ============================================================================
 * Thread Execution Configuration
 * ========================================================================== */

/**
 * @brief CONTROL register value for privileged Thread mode using PSP.
 *
 * @details
 * SPSEL is set to select PSP for Thread mode execution.
 * nPRIV is cleared to retain privileged execution.
 */
#define NXT_PORT_CONTROL_PRIVILEGED_PSP     0x02UL

/**
 * @brief CONTROL register value for unprivileged Thread mode using PSP.
 *
 * @details
 * SPSEL is set to select PSP for Thread mode execution.
 * nPRIV is set to enable unprivileged execution.
 */
#define NXT_PORT_CONTROL_UNPRIVILEGED_PSP   0x03UL

/**
 * @brief CONTROL register value for privileged Thread mode using MSP.
 */
#define NXT_PORT_CONTROL_PRIVILEGED_MSP     0x00UL

/* ============================================================================
 * Exception Return Configuration
 * ========================================================================== */

/**
 * @brief Exception return to privileged Thread mode using PSP.
 *
 * @note This value selects a basic integer exception frame.
 */
#define NXT_PORT_EXC_RETURN_THREAD_PSP      0xFFFFFFFDUL

/**
 * @brief Exception return to privileged Thread mode using MSP.
 */
#define NXT_PORT_EXC_RETURN_THREAD_MSP      0xFFFFFFF9UL

/**
 * @brief Exception return to Handler mode using MSP.
 */
#define NXT_PORT_EXC_RETURN_HANDLER_MSP     0xFFFFFFF1UL

/* ============================================================================
 * Floating-Point Unit Configuration
 * ========================================================================== */

/**
 * @brief Indicates whether the target processor implements an FPU.
 *
 * @note STM32F401RE uses an ARM Cortex-M4F processor.
 */
#ifndef NXT_PORT_ARCH_FPU_PRESENT
#define NXT_PORT_ARCH_FPU_PRESENT           1
#endif

/**
 * @brief Enables floating-point context preservation during task switching.
 *
 * @details
 * When enabled, the context-switch implementation must preserve the
 * floating-point registers and associated exception return state.
 *
 * @note The initial context-switch implementation only preserves R4-R11.
 *       Keep this disabled until floating-point context preservation
 *       has been implemented and verified.
 */
#ifndef NXT_PORT_FPU_CONTEXT_SUPPORT
#define NXT_PORT_FPU_CONTEXT_SUPPORT        0
#endif

#if (NXT_PORT_FPU_CONTEXT_SUPPORT == 1) && \
    (NXT_PORT_ARCH_FPU_PRESENT == 0)
#error "FPU context support requires a processor with an FPU"
#endif

/* ============================================================================
 * Architecture Capabilities
 * ========================================================================== */

/**
 * @brief Indicates whether the processor supports the Process Stack Pointer.
 */
#define NXT_PORT_HAS_PSP                    1

/**
 * @brief Indicates whether the processor supports the Main Stack Pointer.
 */
#define NXT_PORT_HAS_MSP                    1

/**
 * @brief Indicates whether the processor supports configurable exception
 *        priorities.
 */
#define NXT_PORT_HAS_EXCEPTION_PRIORITIES   1

/**
 * @brief Indicates whether the processor implements the System Control Block.
 */
#define NXT_PORT_HAS_SCB                    1

/**
 * @brief Indicates whether the processor implements the Data Watchpoint
 *        and Trace unit.
 *
 * @note Individual DWT features must be verified before use.
 */
#define NXT_PORT_HAS_DWT                    1

/**
 * @brief Indicates whether the processor implements a Memory Protection Unit.
 *
 * @note MPU availability and configuration are implementation-dependent.
 */
#define NXT_PORT_HAS_MPU                    1

/* ============================================================================
 * Stack Configuration
 * ========================================================================== */

/**
 * @brief Aligns an address down to the required task stack alignment.
 *
 * @param[in] address Address to align.
 *
 * @return Aligned address.
 */
#define NXT_PORT_ALIGN_STACK_DOWN(address)  \
    ((uintptr_t)(address) &                 \
     ~((uintptr_t)NXT_PORT_STACK_ALIGNMENT - 1U))

/**
 * @brief Checks whether an address satisfies the required stack alignment.
 *
 * @param[in] address Address to check.
 *
 * @return true if the address is aligned; otherwise false.
 */
#define NXT_PORT_IS_STACK_ALIGNED(address)  \
    ((((uintptr_t)(address)) &             \
      ((uintptr_t)NXT_PORT_STACK_ALIGNMENT - 1U)) == 0U)

/* ============================================================================
 * Architecture Configuration Validation
 * ========================================================================== */

#if (NXT_PORT_STACK_ALIGNMENT != 8U)
#error "ARM Cortex-M4 port requires 8-byte stack alignment"
#endif

#if (NXT_PORT_STACK_WORD_SIZE != 4U)
#error "ARM Cortex-M4 port requires 32-bit stack words"
#endif

#endif /* NXT_PORT_ARCH_H */

/*==============================================================================
 *                              END OF FILE
 *============================================================================*/
