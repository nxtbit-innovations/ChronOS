# Kernel Architecture

NxtCore-SRT is a single-core RTOS. The current firmware harness uses the Cortex-M4 port. The kernel owns the scheduler, task state, timeout processing and object state. The architecture port owns exception entry, context switching and interrupt masking. The application provides startup, the tick source and caller-owned task stacks and object storage.

## Task and syscall flow

Task calls enter through the public API in `nxt_api.h`. Syscall wrappers marshal requests for SVC, and the dispatcher selects a handler from the syscall table. A service that blocks moves the caller out of READY state. An object operation or timeout makes it READY and publishes its wait result before it resumes. PendSV performs the context switch. See [PendSV context switching](context-switch.md).

The two selectable scheduler policies are fixed priority and fixed priority with round robin among equal priorities. Check the [configuration guide](../guides/configuration.md) for build settings.

## Interrupts and timers

Trusted peripheral interrupts may read ticks, give or immediately take a semaphore, set event flags, or send to a queue with no wait. Those calls enter the dispatcher directly. Event flags and queue sends have additional ISR bounds documented on the public functions. Higher-priority ready tasks are switched in through PendSV after exception processing permits it.

Software timer callbacks run during tick processing with interrupts masked. Keep callbacks bounded and nonblocking. Measure the full tick and interrupt-mask duration at the supported workload limits before qualifying a release.

## Components and limitations

The kernel provides mutexes, semaphores, event flags, queues, mailboxes, stream buffers, fixed-block pools and software timers. Component support is selected through Kconfig. Queue, mailbox, stream and memory-pool operations currently use immediate access. Callers retain ownership of object storage throughout its registered lifetime.

Object and syscall checks provide logical access control. Applications share the address space, so the release assumes trusted tasks. Mutexes do not provide priority inheritance. Applications must bound mutex hold times and account for priority inversion.
