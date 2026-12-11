/**
 * @file    sched_test_basic_priority_main.c
 * @brief   Scheduler Test 01 - Basic Priority Scheduling
 *
 * Coverage:
 *   - Priority-based scheduling
 *   - Task creation
 *   - Task delay
 *   - Basic preemption
 *   - Idle task
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS   512U

#define HIGH_PRIORITY      3U
#define LOW_PRIORITY       1U

#define HIGH_DELAY_MS      100U
#define LOW_DELAY_MS       100U

static uint32_t high_stack[STACK_SIZE_WORDS];
static uint32_t low_stack[STACK_SIZE_WORDS];

static nxt_tcb_t high_tcb;
static nxt_tcb_t low_tcb;

static volatile uint32_t high_count;
static volatile uint32_t low_count;

int __io_putchar(int ch)
{
    while (!(USART2->SR & USART_SR_TXE)) {
    }

    USART2->DR = (uint8_t)ch;

    return ch;
}

static void uart2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER &= ~(3U << (2U * 2U));
    GPIOA->MODER |=  (2U << (2U * 2U));

    GPIOA->AFR[0] &= ~(0xFU << (4U * 2U));
    GPIOA->AFR[0] |=  (7U << (4U * 2U));

    GPIOA->OTYPER &= ~(1U << 2U);
    GPIOA->OSPEEDR |= (3U << (2U * 2U));

    GPIOA->PUPDR &= ~(3U << (2U * 2U));
    GPIOA->PUPDR |=  (1U << (2U * 2U));

    USART2->BRR = 0x008B;
    USART2->CR1 |= USART_CR1_TE;
    USART2->CR1 |= USART_CR1_UE;
}

static void high_task(void *arg)
{
    (void)arg;

    printf("[TASK] HIGH started\r\n");

    while (1) {
        high_count++;

        if ((high_count % 10U) == 0U) {
            printf("[HIGH] iterations=%lu\r\n", high_count);
        }

        nxt_delay(HIGH_DELAY_MS);
    }
}

static void low_task(void *arg)
{
    (void)arg;

    printf("[TASK] LOW started\r\n");

    while (1) {
        low_count++;

        if ((low_count % 10U) == 0U) {
            printf("[LOW] iterations=%lu\r\n", low_count);
        }

        nxt_delay(LOW_DELAY_MS);
    }
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Scheduler Test 01\r\n");
    printf("Basic Priority Scheduling\r\n");
    printf("========================================\r\n");

    printf("[INIT] Configuring SysTick\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    printf("[INIT] Initializing NxtCore\r\n");

    nxt_os_init();

    printf("[INIT] Creating HIGH task P=%u\r\n", HIGH_PRIORITY);

    nxt_task_create(
        &high_tcb,
        high_task,
        NULL,
        (uint8_t *)"High",
        high_stack,
        STACK_SIZE_WORDS,
        HIGH_PRIORITY
    );

    printf("[INIT] Creating LOW task P=%u\r\n", LOW_PRIORITY);

    nxt_task_create(
        &low_tcb,
        low_task,
        NULL,
        (uint8_t *)"Low",
        low_stack,
        STACK_SIZE_WORDS,
        LOW_PRIORITY
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
