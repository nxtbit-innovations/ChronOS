/**
 * @file    main.c
 * @brief   Scheduler Test 06 - Multi-Level Priority Chain
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS 512U

static uint32_t stack1[STACK_SIZE_WORDS];
static uint32_t stack2[STACK_SIZE_WORDS];
static uint32_t stack3[STACK_SIZE_WORDS];

static nxt_tcb_t tcb1;
static nxt_tcb_t tcb2;
static nxt_tcb_t tcb3;

static volatile uint32_t count1;
static volatile uint32_t count2;
static volatile uint32_t count3;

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

static void task_p1(void *arg)
{
    (void)arg;

    printf("[TASK] P1 started\r\n");

    while (1) {
        count1++;
        printf("[P1] iteration=%lu\r\n", count1);
        nxt_delay(100U);
    }
}

static void task_p2(void *arg)
{
    (void)arg;

    printf("[TASK] P2 started\r\n");

    while (1) {
        count2++;
        printf("[P2] iteration=%lu\r\n", count2);
        nxt_delay(150U);
    }
}

static void task_p3(void *arg)
{
    (void)arg;

    printf("[TASK] P3 started\r\n");

    while (1) {
        count3++;
        printf("[P3] iteration=%lu\r\n", count3);
        nxt_delay(200U);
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
    printf("NxtCore Scheduler Test 06\r\n");
    printf("Multi-Level Priority Chain\r\n");
    printf("========================================\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        while (1) {}
    }

    nxt_os_init();

    nxt_task_create(
        &tcb1, task_p1, NULL,
        (uint8_t *)"Priority 1",
        stack1, STACK_SIZE_WORDS, 1U
    );

    nxt_task_create(
        &tcb2, task_p2, NULL,
        (uint8_t *)"Priority 2",
        stack2, STACK_SIZE_WORDS, 2U
    );

    nxt_task_create(
        &tcb3, task_p3, NULL,
        (uint8_t *)"Priority 3",
        stack3, STACK_SIZE_WORDS, 3U
    );

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {}
}
