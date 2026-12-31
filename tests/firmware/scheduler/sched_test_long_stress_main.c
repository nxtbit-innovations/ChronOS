/**
 * @file    sched_test_long_stress_main.c
 * @brief   Scheduler Test 09 - Long Running Stress
 *
 * Run this for several minutes.
 *
 * Coverage:
 *   - Long-term scheduler stability
 *   - Repeated context switching
 *   - Repeated task blocking/wakeup
 *   - Task state stability
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS 512U
#define TASK_COUNT       8U

static uint32_t stacks[TASK_COUNT][STACK_SIZE_WORDS];
static nxt_tcb_t tcbs[TASK_COUNT];

static volatile uint32_t counters[TASK_COUNT];

static const uint32_t delays[TASK_COUNT] = {
    10U,
    37U,
    15U,
    50U,
    20U,
    73U,
    101U,
    137U
};

static const uint32_t priorities[TASK_COUNT] = {
    1U,
    1U,
    2U,
    2U,
    3U,
    3U,
    1U,
    2U
};

int __io_putchar(int ch)
{
    while (!(USART2->SR & USART_SR_TXE)) {}
    USART2->DR = (uint8_t)ch;
    return ch;
}

static void uart2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER &= ~(3U << 4U);
    GPIOA->MODER |=  (2U << 4U);

    GPIOA->AFR[0] &= ~(0xFU << 8U);
    GPIOA->AFR[0] |=  (7U << 8U);

    GPIOA->OTYPER &= ~(1U << 2U);
    GPIOA->OSPEEDR |= (3U << 4U);

    GPIOA->PUPDR &= ~(3U << 4U);
    GPIOA->PUPDR |=  (1U << 4U);

    USART2->BRR = 0x008B;
    USART2->CR1 |= USART_CR1_TE;
    USART2->CR1 |= USART_CR1_UE;
}

#define DEFINE_STRESS_TASK(N)                                      \
static void task_##N(void *arg)                                  \
{                                                                 \
    (void)arg;                                                    \
    printf("[TASK] T%u started P=%lu D=%lums\r\n",                \
           (unsigned)((N) + 1U),                                  \
           priorities[(N)],                                       \
           delays[(N)]);                                          \
    while (1) {                                                   \
        counters[(N)]++;                                          \
        nxt_delay(delays[(N)]);                                   \
    }                                                             \
}

DEFINE_STRESS_TASK(0)
DEFINE_STRESS_TASK(1)
DEFINE_STRESS_TASK(2)
DEFINE_STRESS_TASK(3)
DEFINE_STRESS_TASK(4)
DEFINE_STRESS_TASK(5)
DEFINE_STRESS_TASK(6)
DEFINE_STRESS_TASK(7)

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 09\r\n");
    printf("Long Running Stress\r\n");
    printf("========================================\r\n");

    printf("[TEST] Run continuously for several minutes\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

#define CREATE(N)                                                  \
    nxt_task_create(                                               \
        &tcbs[(N)],                                                \
        task_##N,                                                  \
        NULL,                                                      \
        (uint8_t *)"Stress " #N,                                   \
        stacks[(N)],                                               \
        STACK_SIZE_WORDS,                                          \
        priorities[(N)]                                            \
    )

    CREATE(0);
    CREATE(1);
    CREATE(2);
    CREATE(3);
    CREATE(4);
    CREATE(5);
    CREATE(6);
    CREATE(7);

#undef CREATE

    printf("[INIT] All stress tasks created\r\n");
    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
