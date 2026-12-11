/******************************************************************************
 * @file    bench_irq_wakeup_main.c
 * @author  NxtCore-SRT
 * @version 1.0.0
 * @brief   Measure external IRQ and semaphore worker latency.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_bench_gpio.h"

#define NXT_BENCH_WORKER_STACK_WORDS 256U

static nxt_semaphore_t signal;
static nxt_tcb_t worker;
static _Alignas(8) uint32_t worker_stack[NXT_BENCH_WORKER_STACK_WORDS];

/** @brief Configure PA0 as a rising-edge EXTI input with a pull-down. */
static void nxt_bench_trigger_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->AHB1ENR;
    (void)RCC->APB2ENR;

    GPIOA->MODER &= ~3UL;
    GPIOA->PUPDR = (GPIOA->PUPDR & ~3UL) | 2UL;
    SYSCFG->EXTICR[0] &= ~0xFUL;
    EXTI->FTSR &= ~1UL;
    EXTI->RTSR |= 1UL;
    EXTI->PR = 1UL;
    EXTI->IMR |= 1UL;
    NVIC_ClearPendingIRQ(EXTI0_IRQn);
    NVIC_SetPriority(EXTI0_IRQn, 5U);
}

/** @brief Acknowledge the external trigger and signal the worker. */
void EXTI0_IRQHandler(void)
{
    NXT_BENCH_ISR_BEGIN();
    EXTI->PR = 1UL;
    (void)nxt_semaphore_give(&signal);
    NXT_BENCH_ISR_END();
    __DSB();
}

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
 * @brief Mark task resumption after each successful semaphore wait.
 *
 * @param[in] argument Unused task argument.
 */
static void nxt_bench_worker(void *argument)
{
    (void)argument;
    NVIC_EnableIRQ(EXTI0_IRQn);

    for (;;) {
        NXT_BENCH_WORKER_REARM();
        if (nxt_semaphore_take(&signal, NXT_WAIT_FOREVER) == NXT_KERNEL_OK) {
            NXT_BENCH_WORKER_READY();
            /* Hold the output long enough for the analyzer to capture it. */
            (void)nxt_delay(1U);
        }
    }
}

/**
 * @brief Start the external IRQ wakeup fixture.
 *
 * @return Does not return during normal execution.
 */
int main(void)
{
    nxt_bench_gpio_init(NXT_BENCH_TICK_PIN | NXT_BENCH_ISR_PIN |
        NXT_BENCH_WORKER_PIN | NXT_BENCH_PORT_PINS);

    if (nxt_os_init() == NXT_KERNEL_OK &&
        nxt_semaphore_create(&signal, 0U, 1U, NXT_PRIV_USER, NXT_PERM_NONE,
            NXT_OBJECT_FLAG_STATIC) == NXT_KERNEL_OK &&
        nxt_object_set_shared(&signal.object) == NXT_KERNEL_OK &&
        nxt_task_create(&worker, nxt_bench_worker, NULL, (uint8_t *)"BenchWorker",
            worker_stack, NXT_BENCH_WORKER_STACK_WORDS, 1U) == NXT_KERNEL_OK) {
        nxt_bench_trigger_init();
        if (SysTick_Config(SystemCoreClock / 1000U) == 0U) {
            (void)nxt_os_start();
        }
    }

    for (;;) {
    }
}
