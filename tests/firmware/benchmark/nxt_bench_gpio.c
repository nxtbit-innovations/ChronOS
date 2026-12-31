/******************************************************************************
 * @file    nxt_bench_gpio.c
 * @author  NxtCore-SRT
 * @version 1.0.0
 * @brief   Initialize timing benchmark GPIO outputs.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_bench_gpio.h"

#define NXT_BENCH_GPIO_PINS (NXT_BENCH_TICK_PIN | NXT_BENCH_ISR_PIN | \
    NXT_BENCH_WORKER_PIN | NXT_BENCH_PENDSV_PIN | NXT_BENCH_MASK_PIN)

/* =============================================================================
 * Public Functions
 * ============================================================================= */

/**
 * @brief Initialize selected GPIOB pins as push-pull outputs.
 *
 * @param[in] pins Benchmark output mask. Other GPIOB pins remain unchanged.
 *
 * @note Initialize before enabling any interrupt that writes a marker.
 */
void nxt_bench_gpio_init(uint32_t pins)
{
    uint32_t fields = 0U;
    uint32_t output_mode = 0U;
    uint32_t output_speed = 0U;

    pins &= NXT_BENCH_GPIO_PINS;
    if (pins == 0U) {
        return;
    }

    for (uint32_t pin = 0U; pin < 16U; ++pin) {
        if ((pins & (1UL << pin)) != 0U) {
            uint32_t shift = 2U * pin;
            fields |= 3UL << shift;
            output_mode |= 1UL << shift;
            output_speed |= 2UL << shift;
        }
    }

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    (void)RCC->AHB1ENR;

    /* Drive the latch low before changing the pin mode. */
    GPIOB->BSRR = pins << 16U;
    GPIOB->OTYPER &= ~pins;
    GPIOB->PUPDR &= ~fields;
    GPIOB->OSPEEDR = (GPIOB->OSPEEDR & ~fields) | output_speed;
    GPIOB->MODER = (GPIOB->MODER & ~fields) | output_mode;
}
