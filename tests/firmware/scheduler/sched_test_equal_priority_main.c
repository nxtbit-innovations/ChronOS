/**
 * @file    main.c
 * @brief   Scheduler Test 02 - Equal Priority Round Robin
 *
 * Coverage:
 *   - Equal-priority scheduling
 *   - Round-robin rotation
 *   - Timeslice handling
 *   - Repeated context switching
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS  512U
#define TEST_PRIORITY     1U

static uint32_t task_a_stack[STACK_SIZE_WORDS];
static uint32_t task_b_stack[STACK_SIZE_WORDS];
static uint32_t task_c_stack[STACK_SIZE_WORDS];

static nxt_tcb_t task_a_tcb;
static nxt_tcb_t task_b_tcb;
static nxt_tcb_t task_c_tcb;

static volatile uint32_t task_a_count;
static volatile uint32_t task_b_count;
static volatile uint32_t task_c_count;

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

static void task_a(void *arg)
{
    (void)arg;

    printf("[TASK] A started\r\n");

    while (1) {
        task_a_count++;

        if ((task_a_count % 1000000U) == 0U) {
            printf("[A] count=%lu\r\n", task_a_count);
        }
    }
}

static void task_b(void *arg)
{
    (void)arg;

    printf("[TASK] B started\r\n");

    while (1) {
        task_b_count++;

        if ((task_b_count % 1000000U) == 0U) {
            printf("[B] count=%lu\r\n", task_b_count);
        }
    }
}

static void task_c(void *arg)
{
    (void)arg;

    printf("[TASK] C started\r\n");

    while (1) {
        task_c_count++;

        if ((task_c_count % 1000000U) == 0U) {
            printf("[C] count=%lu\r\n", task_c_count);
        }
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
    printf("NxtCore Scheduler Test 02\r\n");
    printf("Equal Priority Round Robin\r\n");
    printf("========================================\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    printf("[INIT] NxtCore init\r\n");

    nxt_os_init();

    printf("[INIT] Creating A/B/C priority=%u\r\n", TEST_PRIORITY);

    nxt_task_create(
        &task_a_tcb, task_a, NULL,
        (uint8_t *)"Task A",
        task_a_stack, STACK_SIZE_WORDS,
        TEST_PRIORITY
    );

    nxt_task_create(
        &task_b_tcb, task_b, NULL,
        (uint8_t *)"Task B",
        task_b_stack, STACK_SIZE_WORDS,
        TEST_PRIORITY
    );

    nxt_task_create(
        &task_c_tcb, task_c, NULL,
        (uint8_t *)"Task C",
        task_c_stack, STACK_SIZE_WORDS,
        TEST_PRIORITY
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
