/******************************************************************************
 * @file    test_common.h
 * @author  NxtCore-SRT
 * @brief   Shared helpers for NxtCore firmware tests.
 *
 * @copyright
 * Copyright (c) 2026 NxtCore-SRT.
 * All rights reserved.
 ******************************************************************************/

#ifndef NXT_FIRMWARE_TEST_COMMON_H
#define NXT_FIRMWARE_TEST_COMMON_H

#include "stm32f401xe.h"
#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_trace.h"

#include <stdint.h>
#include <stdio.h>

#define NXT_TEST_API_OK ((nxt_api_status_t)NXT_SYSCALL_OK)

static void nxt_test_uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA->MODER &= ~(3U << 4U);
    GPIOA->MODER |= (2U << 4U);
    GPIOA->AFR[0] &= ~(0xFU << 8U);
    GPIOA->AFR[0] |= (7U << 8U);
    GPIOA->OTYPER &= ~(1U << 2U);
    GPIOA->OSPEEDR |= (3U << 4U);
    GPIOA->PUPDR &= ~(3U << 4U);
    GPIOA->PUPDR |= (1U << 4U);

    USART2->BRR = 0x008B;
    USART2->CR1 |= USART_CR1_TE;
    USART2->CR1 |= USART_CR1_UE;
}

int __io_putchar(int ch)
{
    while ((USART2->SR & USART_SR_TXE) == 0U) {
    }

    USART2->DR = (uint8_t)ch;
    return ch;
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

static void nxt_test_init(void)
{
    nxt_test_uart_init();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");
        for (;;) {
        }
    }
    nxt_os_init();
}

#define NXT_TEST_ASSERT(condition, suite_id, bit, result_mask) \
    do { \
        if (!(condition)) { \
            printf("[FAIL] %s\r\n", #condition); \
            NXTRACE_EVENT_PARAM(NXT_TRACE_EVENT_USER, suite_id, bit); \
            for (;;) { \
                (void)nxt_delay(100U); \
            } \
        } \
        (result_mask) |= (bit); \
    } while (0)

#define NXT_TEST_FINISH(suite_id, result_mask) \
    do { \
        printf("[PASS] suite=0x%04lX checks=0x%08lX\r\n", \
               (unsigned long)(suite_id), \
               (unsigned long)(result_mask)); \
        NXTRACE_EVENT_PARAM( \
            NXT_TRACE_EVENT_USER, \
            (suite_id), \
            (result_mask)); \
    } while (0)

#endif
