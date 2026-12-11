# NxtCore-SRT Architecture Progress Report

## Project Overview

NxtCore-SRT is a security-oriented Real-Time Operating System (RTOS) designed for ARM Cortex-M microcontrollers. The architecture follows a microkernel-inspired design where user applications access kernel services exclusively through a secure system call (SVC) interface. The project emphasizes modularity, privilege separation, kernel object management, and secure firmware design.

---

# Completed Components

## 1. Kernel Core

The kernel core has been implemented with a modular architecture responsible for system initialization, kernel startup, scheduling, interrupt management, and overall system control.

### Completed

* Kernel initialization
* Kernel start sequence
* Kernel state management
* Critical section management
* Tick management
* Panic handling
* Debug infrastructure

---

## 2. Task Management

A complete static task management subsystem has been implemented.

### Features

* Static task creation
* Stack initialization
* Task Control Block (TCB)
* Ready state
* Running state
* Blocked state
* Suspended state
* Task deletion framework
* Context initialization
* Stack watermark support
* Stack pattern initialization

---

## 3. Scheduler

A priority-based preemptive scheduler has been implemented.

### Features

* Priority scheduling
* Round-robin scheduling within same priority
* Time slicing
* Ready list management
* Context switching
* Task blocking
* Task unblocking
* Scheduler locking
* Scheduler tick update

---

## 4. ARM Cortex-M Port Layer

The hardware abstraction layer for Cortex-M has been implemented.

### Features

* PendSV context switching
* SVC handling
* PSP/MSP switching
* EXC_RETURN handling
* First task startup
* Assembly context save
* Assembly context restore
* Interrupt priority configuration

---

## 5. Secure System Call Framework

A secure syscall interface has been implemented.

### Architecture

```
Application

↓

API Layer

↓

SVC Instruction

↓

SVC Handler

↓

Syscall Dispatcher

↓

Validation Layer

↓

Kernel Service
```

### Features

* SVC dispatcher
* Syscall request object
* Syscall validation
* Permission validation
* Privilege validation
* Magic number validation
* Version checking
* Argument validation
* Dispatch table

---

## 6. Kernel Object Manager

Every kernel resource derives from a common object model.

### Supported Objects

* Tasks
* Mutexes
* Timers
* Timeout objects

### Object Features

* Object header
* Object type
* Object privilege
* Permission bits
* Magic number
* Flags
* Validation routines

---

## 7. Mutex Implementation

A fully functional mutex subsystem has been implemented.

### Completed Features

* Static mutex creation
* Recursive mutex
* Ownership tracking
* Blocking
* Timeout support
* Wait queues
* Direct ownership transfer
* Validation
* Permission checking

### Planned

* Priority inheritance
* Deadlock detection
* Recursive limit
* Mutex statistics

---

## 8. Timeout Manager

A generic timeout subsystem has been designed.

This module acts as the timing foundation of the entire kernel.

### Features

* Generic timeout objects
* Sorted timeout queue
* Tick expiration
* Timeout callback
* Timeout removal
* Timeout restart
* Object-independent design

Current users

* Mutex
* Software Timer

Future users

* Semaphore
* Queue
* Event Flags
* Delay
* Sleep
* Message Queue

---

## 9. Software Timer Module

Software timers are implemented using the generic timeout subsystem.

### Features

* Static allocation
* One-shot timers
* Periodic timers
* Callback execution
* Timer state management
* Remaining tick query
* Restart
* Stop
* Start

Unlike many RTOS implementations, timers do not maintain their own timer list. They reuse the generic timeout manager, reducing code duplication and improving maintainability.

---

## 10. API Layer

A complete user-facing API layer has been created.

Applications never call kernel functions directly.

Example

```
Application

↓

nxt_timer_start()

↓

SVC

↓

Kernel

↓

Timer Module
```

---

## 11. Security Architecture

Security is a primary design goal.

### Implemented

* SVC request, caller-stack, and platform-memory range validation
* Syscall permission masks and object-owner checks
* Object type and lifecycle validation
* Software stack-canary detection
* Kernel-only timer creation; callbacks execute in privileged tick context

### Security limitations

* Tasks currently run in privileged Thread mode; `privilege` is policy metadata
  and is not translated into hardware privilege state.
* The Cortex-M4 MPU is not configured. Kernel data, task stacks, and application
  data do not have isolated access regions.
* The STM32 linker layout uses a shared RAM region, and some component APIs are
  direct calls rather than SVC services. Setting `CONTROL.nPRIV` alone would
  neither protect kernel RAM without MPU regions nor preserve those direct
  APIs' privileged operations.
* The software stack canary detects some overflows after they occur; it cannot
  prevent writes into adjacent memory.
* Timer callbacks are restricted to bootstrap/kernel-task creation, but still
  execute synchronously in privileged tick context.

NxtCore is not suitable for hostile or mutually untrusted tasks until hardware
privilege separation, MPU region layout, and complete syscall/data isolation
are implemented and verified on the target.

### Planned

* Per-task MPU protection and unprivileged Thread mode
* TrustZone support
* Secure boot
* Firmware authentication
* Signed applications

---

## 12. Current Kernel Object Hierarchy

```
Kernel

├── Scheduler

├── Task Manager

│     └── Task (TCB)

│

├── Timeout Manager

│     ├── Mutex Timeout

│     ├── Timer Timeout

│     ├── Delay Timeout

│     ├── Queue Timeout

│     └── Semaphore Timeout

│

├── Mutex Manager

│

├── Timer Manager

│

├── Syscall Manager

│

└── Object Manager
```

---

# Current Project Status

| Module              | Status   |
| ------------------- | -------- |
| Kernel              | Complete |
| Scheduler           | Complete |
| Task Management     | Complete |
| Context Switching   | Complete |
| ARM Port            | Complete |
| Syscall Framework   | Complete |
| Validation Layer    | Complete |
| Object Manager      | Complete |
| Mutex               | Complete |
| Timeout Manager     | Complete |
| Software Timer      | Complete |
| API Layer           | Complete |
| Security Foundation | Complete |

---

# Next Development Roadmap

## Synchronization

* Binary Semaphore
* Counting Semaphore
* Event Flags
* Condition Variables

---

## IPC

* Queue
* Message Queue
* Mailbox
* Stream Buffer

---

## Memory Management

* Static allocator
* Fixed block allocator
* Heap manager
* Memory pools

---

## Scheduler Improvements

* Priority inheritance
* Priority ceiling
* Tickless idle
* EDF scheduler (optional)

---

## Security

* MPU integration
* Secure memory regions
* Secure task creation
* Capability-based permissions
* Secure object handles
* TrustZone support (STM32MP2)

---

## Diagnostics

* Runtime statistics
* CPU usage
* Per-task profiling
* Stack overflow detection
* Trace recorder
* Event logger

---

## Future Platform Support

* Multi-core scheduling
* SMP support
* AMP support
* Heterogeneous Cortex-M/A systems
* STM32MP2 secure architecture
* OP-TEE integration

---

# Long-Term Vision

NxtCore-SRT is intended to evolve into a secure, production-grade embedded operating system featuring:

* Microkernel-inspired architecture
* Secure system call interface
* Object-oriented kernel design
* Generic timeout engine
* Modular synchronization primitives
* Secure firmware update support
* Secure boot
* MPU and TrustZone protection
* Multi-core support
* Industrial-grade diagnostics
* Safety-critical and IoT deployment readiness

The current implementation establishes a strong architectural foundation on which advanced synchronization, IPC, memory management, and security capabilities can be built incrementally.
