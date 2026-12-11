# NxtCore-SRT Architecture

## 1. Overview

NxtCore-SRT is structured as a modular real-time operating system.

The architecture separates the system into several layers:

```text
+--------------------------------------------------+
|                  Application                     |
+--------------------------------------------------+
|              Public NxtCore API                 |
+--------------------------------------------------+
|              System Call Interface              |
+--------------------------------------------------+
|                   Kernel                         |
|                                                  |
|  Scheduler | Tasks | IPC | Sync | Timers | ... |
+--------------------------------------------------+
|          Architecture / Port Layer               |
+--------------------------------------------------+
|                Hardware / MCU                    |
+--------------------------------------------------+
```

The purpose of this separation is to keep hardware-dependent functionality isolated from the portable kernel implementation.

## 2. Source Architecture

The major source directories are:

```text
api/
kernel/
modules/
port/
```

### `api/`

Contains public interfaces exposed to applications and other software components.

### `kernel/`

Contains the core operating-system implementation.

### `modules/`

Contains higher-level NxtCore modules such as:

* `nxtChannel`
* `nxtTrace`
* `nxtTest`

### `port/`

Contains architecture- and processor-specific functionality.

## 3. Kernel Architecture

The kernel contains several independent subsystems.

```text
Kernel
├── Core
├── Scheduler
├── Task
├── Synchronization
│   ├── Mutex
│   ├── Semaphore
│   └── Event Flags
├── IPC
│   ├── Queue
│   ├── Mailbox
│   ├── Message Buffer
│   └── Stream Buffer
├── Timer
├── Memory
├── System Call
├── Statistics
└── Panic
```

Each subsystem should have a clear responsibility and a well-defined interface.

## 4. Scheduler

The scheduler is responsible for selecting the task that should execute.

The scheduler maintains the current execution state and selects the next runnable task according to the configured scheduling policy.

The architecture supports multiple scheduling policies, including:

* Fixed-priority scheduling
* Round-robin scheduling
* Priority-based round-robin scheduling

The scheduler is separated from policy selection so that scheduling algorithms can evolve without requiring a complete rewrite of the scheduler.

### Scheduling Flow

```text
Task becomes READY
       |
       v
Ready Queue
       |
       v
Scheduler Policy
       |
       v
Next Task Selection
       |
       v
Context Switch
       |
       v
Running Task
```

## 5. Task Management

A task represents an independently schedulable execution context.

A task normally contains:

* Task entry function
* Task argument
* Priority
* Stack
* Execution state
* Scheduling information
* Kernel bookkeeping information

Typical task states include:

```text
READY
RUNNING
BLOCKED
SUSPENDED
TERMINATED
```

The exact state model is defined by the current kernel implementation.

## 6. Context Switching

Context switching is architecture dependent.

For ARM Cortex-M systems, the port layer is responsible for the low-level context-switch mechanism.

The kernel scheduler determines **which task** should execute.

The architecture-specific port determines **how processor execution is transferred** from the current task to the selected task.

This separation allows the scheduler to remain portable.

## 7. Synchronization

NxtCore provides synchronization primitives for coordinating concurrent execution.

Current synchronization components include:

* Mutexes
* Semaphores
* Event flags

### Mutex

A mutex provides exclusive ownership of a shared resource.

The kernel tracks ownership and supports blocking behavior according to the configured API.

### Semaphore

A semaphore provides synchronization through a counter-based mechanism.

It can be used for resource counting or task synchronization.

### Event Flags

Event flags allow tasks to synchronize using one or more application-defined events.

## 8. Inter-Task Communication

NxtCore provides multiple IPC mechanisms.

```text
IPC
├── Queue
├── Mailbox
├── Message Buffer
└── Stream Buffer
```

Each mechanism is intended for a different communication pattern.

### Queue

Queues provide ordered communication between tasks using discrete items.

### Mailbox

Mailboxes provide message-oriented communication using mailbox semantics.

### Message Buffer

Message buffers are intended for variable-sized messages while preserving message boundaries.

### Stream Buffer

Stream buffers provide byte-stream communication where message boundaries are not necessarily preserved.

## 9. Timers

The timer subsystem provides time-based kernel functionality.

Timers can be used to execute or trigger actions after a specified period.

Timer behavior must remain deterministic and should not introduce unnecessary blocking into kernel execution.

## 10. Memory

Memory management is separated from the higher-level kernel services.

Memory-related functionality should provide predictable behavior suitable for embedded systems.

Where possible, kernel components should avoid unnecessary dynamic allocation in timing-critical execution paths.

## 11. System Calls

NxtCore provides a system-call mechanism for separating application-level requests from privileged kernel functionality.

Conceptually:

```text
Application
    |
    | System Call
    v
SVC / System Call Handler
    |
    v
System Call Dispatcher
    |
    v
Kernel Service
```

The system-call layer provides a controlled interface into kernel services.

## 12. Interrupts

Interrupt handling is architecture dependent.

The port layer provides the low-level interrupt integration required by the processor.

Kernel interrupt-related operations should remain minimal and deterministic.

Long-running application work should normally be deferred to tasks rather than performed directly inside interrupt handlers.

## 13. Trace Architecture

NxtCore includes tracing infrastructure for observing kernel behavior.

The trace system can record events such as:

* Task state changes
* Task switches
* Kernel ticks
* Synchronization events
* Other kernel-defined events

Trace transport is separated from trace generation.

For example:

```text
Kernel Event
     |
     v
NxTrace
     |
     +----> ITM
     |
     +----> RTT
     |
     v
Host Trace Analyzer
```

This architecture allows different transport mechanisms to be used without changing kernel event generation.

## 14. Modules

Modules extend the core kernel without unnecessarily coupling additional functionality into the kernel itself.

### nxtChannel

`nxtChannel` provides communication channels and transport backends.

Current backend implementations include:

* ITM
* RTT

### nxtTrace

`nxtTrace` provides trace functionality and trace-related interfaces.

### nxtTest

`nxtTest` provides testing infrastructure for validating NxtCore components.

## 15. Port Layer

The port layer isolates processor-specific functionality.

For an ARM Cortex-M target, this can include:

* Context switching
* Stack initialization
* Interrupt integration
* System tick integration
* Processor-specific control registers
* Architecture-specific startup behavior

The objective is to minimize architecture-specific code in the portable kernel.

## 16. Configuration

NxtCore uses Kconfig for build-time feature selection.

Configuration controls which kernel and module functionality is included.

The configuration process is:

```text
Kconfig
   |
   v
menuconfig / configuration
   |
   v
.config
   |
   v
Generated configuration header
   |
   v
C/C++ build
```

Configuration should be deterministic and reproducible.

## 17. Design Principles

The architecture follows these principles:

### Separation of concerns

Each subsystem should have one clear responsibility.

### Portability

Architecture-specific code should remain inside the port layer.

### Determinism

Real-time behavior should be predictable and measurable.

### Configurability

Unused functionality should be removable through configuration.

### Testability

Kernel components should be independently testable where practical.

### Observability

Important kernel behavior should be traceable and measurable.

### Maintainability

Interfaces should remain explicit, small, and understandable.
