# NxtCore RTOS Development Roadmap

> **Project:** NxtCore-SRT
> **Status:** Core Scheduler Phase

---

# Progress Legend

* ✅ Completed
* 🚧 In Progress
* ⏳ Planned
* ❌ Not Started

---

# Phase 1 - Core Kernel

## Kernel

| Status | Feature                    |
| ------ | -------------------------- |
| ✅      | Kernel initialization      |
| ✅      | Kernel start               |
| ✅      | Critical section API       |
| ✅      | Tick handler               |
| ✅      | Idle task                  |
| ❌      | Kernel version information |
| ❌      | Runtime statistics         |

---

## Task Management

| Status | Feature                   |
| ------ | ------------------------- |
| ✅      | Task Control Block (TCB)  |
| ✅      | Task stack initialization |
| ✅      | Static task creation      |
| ✅      | Task start                |
| ✅      | Task yield                |
| ✅      | Task delay                |
| ✅     | Task suspend              |
| ✅     | Task resume               |
| ❌     | Task delete               |
| ❌      | Task exit hook            |
| ❌      | Dynamic task creation     |
| ❌      | Dynamic task deletion     |
| ❌      | Task naming               |
| ❌      | Task priority change      |
| ❌      | Task state query          |

---

## Scheduler

| Status | Feature               |
| ------ | --------------------- |
| ✅      | Round Robin scheduler |
| ✅      | Ready list            |
| ✅      | Delay list            |
| ✅     | Suspended list        |
| ❌     | Deleted task list     |
| ✅      | Context switch        |
| ✅      | First task launch     |
| ✅      | SysTick integration   |
| ✅      | Priority scheduler    |
| ✅      | Time slicing          |
| ❌      | Scheduler lock        |
| ❌      | Tickless idle         |

---

## Port Layer (ARM Cortex-M)

| Status | Feature               |
| ------ | --------------------- |
| ✅      | PSP support           |
| ✅      | PendSV context switch |
| ✅      | SVC first task launch |
| ✅      | SysTick handler       |
| ✅      | Initial stack frame   |
| ❌      | FPU context switching |
| ❌      | MPU support           |
| ❌      | TrustZone support     |

---

# Phase 2 - Synchronization

## Semaphore

| Status | Feature            |
| ------ | ------------------ |
| ❌      | Binary semaphore   |
| ❌      | Counting semaphore |
| ❌      | ISR-safe give/take |
| ❌      | Timeout support    |

---

## Mutex

| Status | Feature              |
| ------ | -------------------- |
| ❌      | Recursive mutex      |
| ❌      | Priority inheritance |
| ❌      | Mutex timeout        |

---

## Event Objects

| Status | Feature            |
| ------ | ------------------ |
| ❌      | Event flags        |
| ❌      | Event groups       |
| ❌      | Task notifications |

---

# Phase 3 - Communication

## Queue

| Status | Feature          |
| ------ | ---------------- |
| ❌      | Fixed-size queue |
| ❌      | Blocking send    |
| ❌      | Blocking receive |
| ❌      | ISR API          |
| ❌      | Queue overwrite  |

---

## Message Buffer

| Status | Feature                  |
| ------ | ------------------------ |
| ❌      | Variable-length messages |
| ❌      | Blocking receive         |
| ❌      | ISR support              |

---

## Stream Buffer

| Status | Feature             |
| ------ | ------------------- |
| ❌      | Byte stream         |
| ❌      | Circular buffer     |
| ❌      | Blocking operations |

---

# Phase 4 - Memory Management

## Heap

| Status | Feature                  |
| ------ | ------------------------ |
| ❌      | Heap allocator           |
| ❌      | malloc/free wrapper      |
| ❌      | Multiple heap strategies |

---

## Memory Pool

| Status | Feature               |
| ------ | --------------------- |
| ❌      | Fixed block allocator |
| ❌      | Object pool           |

---

## Stack

| Status | Feature                  |
| ------ | ------------------------ |
| ❌      | Stack overflow detection |
| ❌      | Stack watermark          |
| ❌      | Stack usage statistics   |

---

# Phase 5 - Software Timers

| Status | Feature           |
| ------ | ----------------- |
| ❌      | One-shot timer    |
| ❌      | Periodic timer    |
| ❌      | Timer daemon task |
| ❌      | Timer callback    |

---

# Phase 6 - Advanced Scheduling

| Status | Feature                     |
| ------ | --------------------------- |
| ✅      | Fixed priority scheduling   |
| ✅      | Round Robin within priority |
| ✅      | Time slice configuration    |
| ✅      | Idle task                   |
| ❌      | CPU utilization             |
| ❌      | Tickless idle               |

---

# Phase 7 - ISR Support

| Status | Feature                   |
| ------ | ------------------------- |
| ❌      | ISR-safe queue API        |
| ❌      | ISR-safe semaphore API    |
| ❌      | ISR-safe notification API |
| ❌      | Yield from ISR            |

---

# Phase 8 - Diagnostics

| Status | Feature              |
| ------ | -------------------- |
| ❌      | Assert framework     |
| ❌      | Trace hooks          |
| ❌      | Scheduler statistics |
| ❌      | Task list dump       |
| ❌      | Runtime profiling    |

---

# Phase 9 - POSIX-like Utilities

| Status | Feature           |
| ------ | ----------------- |
| ❌      | Sleep             |
| ❌      | Millisecond delay |
| ❌      | Tick conversion   |
| ❌      | Kernel uptime     |

---

# Phase 10 - Future Features

| Status | Feature                   |
| ------ | ------------------------- |
| ❌      | SMP scheduler             |
| ❌      | EDF scheduler             |
| ❌      | Rate Monotonic Scheduling |
| ❌      | Power management          |
| ❌      | Dynamic frequency scaling |
| ❌      | Secure kernel mode        |
| ❌      | Userspace support         |

---

# Current Milestone

## ✅ Completed

* Cortex-M4 Port
* PSP-based execution
* PendSV context switching
* SVC first task launch
* Round Robin scheduler
* Ready list
* Delay list
* Task creation
* Task yield
* Task delay
* SysTick integration
* Intrusive linked-list infrastructure
* Suspend / Resume

---

## 🚧 Current Work

* Task Delete
* Deleted Task Cleanup
* Scheduler lock
* Syscall validation

---

## Next Target

1. Finish Suspend / Resume
2. Finish Task Delete
3. Idle Task
4. Binary Semaphore
5. Counting Semaphore
6. Mutex (Priority Inheritance)
7. Queue
8. Software Timers
9. Priority Scheduler
10. Tickless Idle
