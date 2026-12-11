/**
 * @file    sched_test_many_task_main.c
 * @brief   Scheduler Test 07 - Many Tasks
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS 512U
#define TASK_COUNT       12U
#define TEST_CYCLES      100U
#define TRACE_CAPTURE_SETTLE_TICKS 10000U

#define DEFINE_TASK(N, P, D)                                      \
static uint32_t stack_##N[STACK_SIZE_WORDS];                     \
static nxt_tcb_t tcb_##N;                                        \
static volatile uint32_t count_##N;                              \
static void task_##N(void *arg)                                  \
{                                                                 \
    (void)arg;                                                    \
    nxt_delay(TRACE_CAPTURE_SETTLE_TICKS);                        \
    printf("[TASK] T" #N " started P=%u\r\n", (unsigned)(P));    \
    while (count_##N < TEST_CYCLES) {                             \
        count_##N++;                                              \
        nxt_delay(D);                                             \
    }                                                             \
    if (nxt_task_suspend(&tcb_##N) != NXT_KERNEL_OK) {            \
        printf("[ERROR] T" #N " could not suspend\r\n");         \
    }                                                             \
    for (;;) {}                                                   \
}

DEFINE_TASK(1,  1U, 10U)
DEFINE_TASK(2,  1U, 20U)
DEFINE_TASK(3,  1U, 30U)
DEFINE_TASK(4,  1U, 40U)

DEFINE_TASK(5,  2U, 15U)
DEFINE_TASK(6,  2U, 25U)
DEFINE_TASK(7,  2U, 35U)
DEFINE_TASK(8,  2U, 45U)

DEFINE_TASK(9,  3U, 20U)
DEFINE_TASK(10, 3U, 30U)
DEFINE_TASK(11, 3U, 40U)
DEFINE_TASK(12, 3U, 50U)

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

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 07\r\n");
    printf("Many Tasks - 12 Tasks\r\n");
    printf("========================================\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

#define CREATE(N, P)                                               \
    nxt_task_create(                                               \
        &tcb_##N, task_##N, NULL,                                  \
        (uint8_t *)"Task " #N,                                     \
        stack_##N, STACK_SIZE_WORDS, P)

    CREATE(1,  1U);
    CREATE(2,  1U);
    CREATE(3,  1U);
    CREATE(4,  1U);

    CREATE(5,  2U);
    CREATE(6,  2U);
    CREATE(7,  2U);
    CREATE(8,  2U);

    CREATE(9,  3U);
    CREATE(10, 3U);
    CREATE(11, 3U);
    CREATE(12, 3U);

#undef CREATE

    printf("[INIT] 12 tasks created\r\n");
    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
