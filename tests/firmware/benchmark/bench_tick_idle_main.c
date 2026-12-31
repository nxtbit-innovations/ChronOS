/******************************************************************************
 * @file    bench_tick_idle_main.c
 * @author  NxtCore-SRT
 * @version 1.0.0
 * @brief   Measure idle kernel tick duration with a GPIO pulse.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_bench_gpio.h"

#ifdef NXT_BENCH_TIMER_COUNT

static nxt_timer_t timers[NXT_BENCH_TIMER_COUNT];

/**
 * @brief Provide a minimal callback for the timer expiry benchmark.
 *
 * @param[in] argument Unused callback argument.
 */
static void nxt_bench_expiry(void *argument)
{
    (void)argument;
}

/**
 * @brief Arm periodic timers at the same deadline before enabling SysTick.
 *
 * @return True when all timers were created and armed.
 */
static bool nxt_bench_arm_timers(void)
{
    for (uint32_t i = 0U; i < NXT_BENCH_TIMER_COUNT; ++i) {
        if (nxt_timer_create(&timers[i], NXT_TIMER_PERIODIC, 100U,
                nxt_bench_expiry, NULL) != NXT_KERNEL_OK ||
            __nxt_internal_timer_start(&timers[i]) != NXT_KERNEL_OK) {
            return false;
        }
    }
    return true;
}

#endif

/** @brief Mark the kernel tick call after startup. */
void SysTick_Handler(void)
{
    if (nxt_kernel_get_state() == NXT_KERNEL_RUNNING) {
        NXT_BENCH_TICK_BEGIN();
        nxt_kernel_tick();
        NXT_BENCH_TICK_END();
    }
}

/**
 * @brief Run the GPIO tick benchmark with the kernel idle task.
 *
 * @return Does not return during normal execution.
 */
int main(void)
{
    nxt_bench_gpio_init(NXT_BENCH_TICK_PIN | NXT_BENCH_PORT_PINS);

    if (nxt_os_init() == NXT_KERNEL_OK) {
#ifdef NXT_BENCH_TIMER_COUNT
        if (!nxt_bench_arm_timers()) {
            for (;;) {
            }
        }
#endif
        if (SysTick_Config(SystemCoreClock / 1000U) == 0U) {
            (void)nxt_os_start();
        }
    }

    for (;;) {
    }
}
