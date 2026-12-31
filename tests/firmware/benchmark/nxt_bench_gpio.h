/******************************************************************************
 * @file    nxt_bench_gpio.h
 * @author  NxtCore-SRT
 * @version 1.0.0
 * @brief   STM32F401 GPIO markers for timing benchmarks.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_BENCH_GPIO_H
#define NXT_BENCH_GPIO_H

#include <stdint.h>
#include "nxt_config.h"

/* =============================================================================
 * Marker Assignments
 * ============================================================================= */

/** @brief PB0 output for the kernel tick interval. */
#define NXT_BENCH_TICK_PIN       (1UL << 0)
/** @brief PB1 output for peripheral ISR entry and exit. */
#define NXT_BENCH_ISR_PIN        (1UL << 1)
/** @brief PB10 output for worker task resumption. */
#define NXT_BENCH_WORKER_PIN     (1UL << 10)
/** @brief PB12 output reserved for an instrumented PendSV case. */
#define NXT_BENCH_PENDSV_PIN     (1UL << 12)
/** @brief PB13 output reserved for an instrumented mask interval. */
#define NXT_BENCH_MASK_PIN       (1UL << 13)

/** @brief GPIO outputs driven by optional Cortex-M4 port probes. */
#if CONFIG_NXT_BENCH_KERNEL_PROBES
#define NXT_BENCH_PORT_PINS (NXT_BENCH_PENDSV_PIN | NXT_BENCH_MASK_PIN)
#else
#define NXT_BENCH_PORT_PINS 0U
#endif

/* =============================================================================
 * GPIO Markers
 * ============================================================================= */

#if defined(CONFIG_NXT_BENCH_ENABLE) && CONFIG_NXT_BENCH_ENABLE
#include "stm32f401xe.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the selected benchmark outputs to low.
 *
 * @param[in] pins Bitwise OR of the NXT_BENCH_*_PIN masks used by the fixture.
 *
 * @note Reserve these GPIOB pins and call once before starting capture.
 */
void nxt_bench_gpio_init(uint32_t pins);

#ifdef __cplusplus
}
#endif

/**
 * @brief Set the selected benchmark marker outputs.
 * @param[in] pins GPIOB marker mask.
 */
#define NXT_BENCH_SET(pins)                        \
    do {                                           \
        GPIOB->BSRR = (uint32_t)(pins);             \
        __asm__ volatile ("" ::: "memory");         \
    } while (0)

/**
 * @brief Clear the selected benchmark marker outputs.
 * @param[in] pins GPIOB marker mask.
 */
#define NXT_BENCH_CLEAR(pins)                      \
    do {                                           \
        __asm__ volatile ("" ::: "memory");         \
        GPIOB->BSRR = (uint32_t)(pins) << 16U;      \
    } while (0)

#else

#define nxt_bench_gpio_init(pins) ((void)0)
#define NXT_BENCH_SET(pins)       ((void)0)
#define NXT_BENCH_CLEAR(pins)     ((void)0)

#endif

/** @brief Mark the start of the kernel tick interval. */
#define NXT_BENCH_TICK_BEGIN()   NXT_BENCH_SET(NXT_BENCH_TICK_PIN)
/** @brief Mark the end of the kernel tick interval. */
#define NXT_BENCH_TICK_END()     NXT_BENCH_CLEAR(NXT_BENCH_TICK_PIN)
/** @brief Mark peripheral ISR entry. */
#define NXT_BENCH_ISR_BEGIN()    NXT_BENCH_SET(NXT_BENCH_ISR_PIN)
/** @brief Mark peripheral ISR exit. */
#define NXT_BENCH_ISR_END()      NXT_BENCH_CLEAR(NXT_BENCH_ISR_PIN)
/** @brief Mark successful completion of the worker wait. */
#define NXT_BENCH_WORKER_READY() NXT_BENCH_SET(NXT_BENCH_WORKER_PIN)
/** @brief Clear the worker marker before entering the next wait. */
#define NXT_BENCH_WORKER_REARM() NXT_BENCH_CLEAR(NXT_BENCH_WORKER_PIN)

#endif /* NXT_BENCH_GPIO_H */
