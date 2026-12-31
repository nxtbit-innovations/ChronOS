/**
 * @file    mutex_test_timeout_main.c
 * @brief   Mutex Test 04 - Lock Timeout
 *
 * Coverage:
 *   - Mutex creation
 *   - Mutex lock
 *   - Mutex contention
 *   - Finite mutex wait timeout
 *   - Failed acquisition after timeout
 *   - Original owner retains ownership
 *   - Mutex unlock after waiter timeout
 *
 * Expected sequence:
 *
 *   MutexOwner:
 *       lock mutex
 *       hold mutex for 100 ms
 *       unlock mutex
 *
 *   MutexWaiter:
 *       wait 20 ms
 *       attempt lock with 30 ms timeout
 *       BLOCK while mutex is owned
 *       timeout
 *       return NXT_SYSCALL_TIMEOUT
 *       never acquire mutex
 *
 * The waiter timeout occurs before the owner releases the mutex.
 */

#include "stm32f401xe.h"

#include "nxt_api.h"
#include "nxt_kernel.h"
#include "nxt_task.h"
#include "nxt_mutex.h"
#include "nxt_object.h"

#include <stdint.h>
#include <stdio.h>

#define STACK_SIZE_WORDS       512U

#define OWNER_PRIORITY         3U
#define WAITER_PRIORITY        1U

#define OWNER_HOLD_MS          100U
#define WAITER_START_DELAY_MS  20U
#define WAITER_TIMEOUT_MS      30U

static uint32_t owner_stack[STACK_SIZE_WORDS];
static uint32_t waiter_stack[STACK_SIZE_WORDS];

static nxt_tcb_t owner_tcb;
static nxt_tcb_t waiter_tcb;

static nxt_mutex_t test_mutex;

static volatile uint32_t owner_lock_status;
static volatile uint32_t owner_unlock_status;
static volatile uint32_t waiter_lock_status;
static volatile uint32_t waiter_unlock_status;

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

static void owner_task(void *arg)
{
    nxt_api_status_t status;

    (void)arg;

    printf("[TASK] MutexOwner started\r\n");

    printf("[OWNER] Locking mutex\r\n");

    status = nxt_mutex_lock(&test_mutex, NXT_NO_WAIT);

    owner_lock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[OWNER] Lock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[OWNER] Mutex acquired\r\n");

    /*
     * Keep the mutex locked longer than the waiter's timeout.
     *
     * Waiter:
     *   starts at approximately 20 ms
     *   waits for 30 ms
     *   timeout occurs at approximately 50 ms
     *
     * Owner:
     *   releases at approximately 100 ms
     */
    printf("[OWNER] Holding mutex for %lu ms\r\n",
           (unsigned long)OWNER_HOLD_MS);

    nxt_delay(OWNER_HOLD_MS);

    printf("[OWNER] Unlocking mutex\r\n");

    status = nxt_mutex_unlock(&test_mutex);

    owner_unlock_status = (uint32_t)status;

    if (status != NXT_SYSCALL_OK) {
        printf("[OWNER] Unlock failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[OWNER] Mutex released\r\n");

    while (1) {
        nxt_delay(1000U);
    }
}

static void waiter_task(void *arg)
{
    nxt_api_status_t status;

    (void)arg;

    printf("[TASK] MutexWaiter started\r\n");

    /*
     * Allow the owner to acquire the mutex first.
     */
    nxt_delay(WAITER_START_DELAY_MS);

    printf("[WAITER] Attempting mutex lock\r\n");

    printf("[WAITER] Timeout = %lu ms\r\n",
           (unsigned long)WAITER_TIMEOUT_MS);

    /*
     * The owner still holds the mutex.
     *
     * This task must block and eventually return with a
     * timeout status because the owner does not release
     * the mutex within the requested timeout.
     */
    status = nxt_mutex_lock(&test_mutex, WAITER_TIMEOUT_MS);

    waiter_lock_status = (uint32_t)status;

    if (status == NXT_KERNEL_TIMEOUT) {
        printf("[WAITER] Mutex lock timed out as expected\r\n");
    } else if (status == NXT_SYSCALL_OK) {
        /*
         * This is unexpected for this test. The owner should
         * still own the mutex when the timeout expires.
         */
        printf("[WAITER] ERROR: Mutex acquired unexpectedly\r\n");

        /*
         * If ownership was actually transferred, release it
         * to avoid leaving the mutex permanently locked.
         */
        status = nxt_mutex_unlock(&test_mutex);

        waiter_unlock_status = (uint32_t)status;

        while (1) {
        }
    } else {
        printf("[WAITER] Unexpected lock status: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    /*
     * The waiter must NOT unlock the mutex after a timeout,
     * because it never became the owner.
     */
    printf("[WAITER] Confirmed mutex was not acquired\r\n");

    while (1) {
        nxt_delay(1000U);
    }
}

void SysTick_Handler(void)
{
    nxt_kernel_tick();
}

int main(void)
{
    nxt_api_status_t status;

    uart2_init();

    printf("\r\n========================================\r\n");
    printf("NxtCore Mutex Test 04\r\n");
    printf("Mutex Lock Timeout\r\n");
    printf("========================================\r\n");

    printf("[INIT] Configuring SysTick\r\n");

    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        printf("[ERROR] SysTick configuration failed\r\n");

        while (1) {
        }
    }

    printf("[INIT] Initializing NxtCore\r\n");

    nxt_os_init();

    printf("[INIT] Creating mutex\r\n");

    status = nxt_mutex_create(&test_mutex);

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Mutex creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    if (nxt_object_set_shared(&test_mutex.obj_header) != NXT_KERNEL_OK) {
        while (1) {
        }
    }

    printf("[INIT] Mutex created\r\n");

    printf("[INIT] Creating MutexOwner P=%u\r\n",
           OWNER_PRIORITY);

    status = nxt_task_create(
        &owner_tcb,
        owner_task,
        NULL,
        (uint8_t *)"MutexOwner",
        owner_stack,
        STACK_SIZE_WORDS,
        OWNER_PRIORITY
    );

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Owner task creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[INIT] Creating MutexWaiter P=%u\r\n",
           WAITER_PRIORITY);

    status = nxt_task_create(
        &waiter_tcb,
        waiter_task,
        NULL,
        (uint8_t *)"MutexWaiter",
        waiter_stack,
        STACK_SIZE_WORDS,
        WAITER_PRIORITY
    );

    if (status != NXT_SYSCALL_OK) {
        printf("[ERROR] Waiter task creation failed: %lu\r\n",
               (unsigned long)status);

        while (1) {
        }
    }

    printf("[INIT] Starting scheduler\r\n");

    nxt_os_start();

    printf("[ERROR] Scheduler returned\r\n");

    while (1) {
    }
}
