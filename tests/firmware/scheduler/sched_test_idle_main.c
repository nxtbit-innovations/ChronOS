/**
 * @file    sched_test_idle_main.c
 * @brief   Scheduler Test 04 - Idle Task Selection
 *
 * Coverage:
 *   - Idle task
 *   - All application tasks blocked
 *   - Wake-up from delay
 *   - Idle priority = 0
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS  512U

static uint32_t task1_stack[STACK_SIZE_WORDS];
static uint32_t task2_stack[STACK_SIZE_WORDS];
static uint32_t task3_stack[STACK_SIZE_WORDS];

static nxt_tcb_t task1_tcb;
static nxt_tcb_t task2_tcb;
static nxt_tcb_t task3_tcb;

static volatile uint32_t task1_count;
static volatile uint32_t task2_count;
static volatile uint32_t task3_count;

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

static void task1(void *arg)
{
    (void)arg;

    printf("[TASK] Task1 started P=1\r\n");

    while (1) {
        task1_count++;

        printf("[TASK1] wake=%lu\r\n", task1_count);

        nxt_delay(1000U);
    }
}

static void task2(void *arg)
{
    (void)arg;

    printf("[TASK] Task2 started P=2\r\n");

    while (1) {
        task2_count++;

        printf("[TASK2] wake=%lu\r\n", task2_count);

        nxt_delay(1000U);
    }
}

static void task3(void *arg)
{
    (void)arg;

    printf("[TASK] Task3 started P=3\r\n");

    while (1) {
        task3_count++;

        printf("[TASK3] wake=%lu\r\n", task3_count);

        nxt_delay(1000U);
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
    printf("NxtCore Scheduler Test 04\r\n");
    printf("Idle Task Selection\r\n");
    printf("========================================\r\n");

    printf("[TEST] All application tasks delay 1000 ms\r\n");
    printf("[TEST] Idle priority must remain 0\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    nxt_task_create(
        &task1_tcb, task1, NULL,
        (uint8_t *)"Task 1",
        task1_stack, STACK_SIZE_WORDS, 1U
    );

    nxt_task_create(
        &task2_tcb, task2, NULL,
        (uint8_t *)"Task 2",
        task2_stack, STACK_SIZE_WORDS, 2U
    );

    nxt_task_create(
        &task3_tcb, task3, NULL,
        (uint8_t *)"Task 3",
        task3_stack, STACK_SIZE_WORDS, 3U
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
