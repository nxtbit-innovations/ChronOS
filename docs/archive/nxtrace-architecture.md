# NxTrace — NxtCore-SRT Trace Framework

Version: 0.1 Draft

---

# 1. Overview

NxTrace is the runtime tracing, logging, profiling and visualization framework for NxtCore-SRT.

Its goals are:

- Real-time kernel tracing
- Task execution visualization
- Timing analysis
- Performance profiling
- Debugging without breakpoints
- Post-mortem analysis
- Production diagnostics

NxTrace is designed to have extremely low runtime overhead and support multiple output transports.

---

# 2. Design Goals

- Zero dynamic allocation
- Very small runtime overhead
- Lock-free event recording
- Timestamp every event
- Portable across Cortex-M and Cortex-A
- Multiple backends
- Viewer independent
- Offline analysis
- Live streaming
- Secure trace support
- Compile-time feature selection

---

# 3. High Level Architecture

The nxTrace architecture consists of:

- Trace generation layer
- Trace processing layer
- Transport layer
- Viewer layer


```text
                    +----------------------+
                    |     User Tasks       |
                    +----------+-----------+
                               |
                               |
                Kernel Trace Macros
                               |
                               v
                    +----------------------+
                    |      nxTrace API     |
                    +----------+-----------+
                               |
                               |
                     Event Encoder Layer
                               |
          +--------------------+--------------------+
          |                    |                    |
          |                    |                    |
          v                    v                    v
   +--------------+     +--------------+     +--------------+
   | Ring Buffer  |     |  SWO / ITM   |     | UART Stream  |
   +--------------+     +--------------+     +--------------+
          |                    |                    |
          +--------------------+--------------------+
                               |
                               |
                         Trace Viewer
                               |
                 +-------------+-------------+
                 |                           |
                 |                           |
        +----------------+          +----------------+
        | nxTrace Viewer |          | SEGGER Viewer  |
        +----------------+          +----------------+
```

## 3.1 Software Layers

Application

↓

Kernel

↓

Trace Macros

↓

Trace Encoder

↓

Trace Transport

↓

Host Viewer

# 4. Major Components

## nxTrace Core

Responsible for

- event recording
- timestamp generation
- buffer management
- filtering
- synchronization

Files

```
nxt_trace.h
nxt_trace.c
```

---

## Event Recorder

Records all kernel events.

Responsibilities

- encode events
- write event packet
- timestamp
- sequence number

Files

```
nxt_trace_event.h
nxt_trace_event.c
```

---

## Timestamp Provider

Provides precise timestamps.

Possible sources

- DWT Cycle Counter
- SysTick
- Hardware Timer
- STM32 TIM
- ARM Generic Timer

Files

```
nxt_trace_timestamp.h
nxt_trace_timestamp.c
```

---

## Ring Buffer

Stores events before transmission.

Properties

- circular
- lock-free
- overwrite mode optional
- fixed size

Files

```
nxt_trace_buffer.h
nxt_trace_buffer.c
```

---

## Transport Layer

Different output transports.

### ITM/SWO

Fastest

```
nxt_trace_itm.c
```

---

### UART

Low cost

```
nxt_trace_uart.c
```

---

### RTT

SEGGER RTT support

```
nxt_trace_rtt.c
```

---

### USB CDC

```
nxt_trace_usb.c
```

---

### File Logging

Future

---

# 5. Event Categories

---

## Scheduler

- Task Create
- Task Delete
- Task Ready
- Task Block
- Task Suspend
- Task Resume
- Context Switch
- Tick

---

## Mutex

- Lock
- Unlock
- Timeout
- Recursive Lock
- Owner Transfer

---

## Semaphore

- Take
- Give
- Timeout

---

## Queue

- Send
- Receive
- Overflow

---

## Timer

- Create
- Start
- Stop
- Restart
- Expire
- Callback

---

## ISR

- Enter
- Exit

---

## Memory

- Allocation
- Free

---

## Kernel

- Panic
- Assert
- Warning
- Boot

---

## User

Application defined events

---

# 6. Trace Packet

Each event should be fixed length.

Example

```
+------------+
| Event ID   |
+------------+
| Timestamp  |
+------------+
| CPU ID     |
+------------+
| Object ID  |
+------------+
| Parameter1 |
+------------+
| Parameter2 |
+------------+
```

Example

```
Task Switch

Timestamp
Old Task
New Task
CPU
```

---

# 7. API

```
nxt_trace_init()

nxt_trace_enable()

nxt_trace_disable()

nxt_trace_event()

nxt_trace_printf()

nxt_trace_flush()
```

---

# 8. Kernel Integration

Scheduler

```
Task Create

↓

NXTRACE_EVENT()
```

Mutex

```
Lock

↓

NXTRACE_EVENT()
```

Timer

```
Expired

↓

NXTRACE_EVENT()
```

Context Switch

```
PendSV

↓

NXTRACE_EVENT()
```

---

# 9. Configuration

```
NXT_CONFIG_TRACE

NXT_CONFIG_TRACE_BUFFER_SIZE

NXT_CONFIG_TRACE_ITM

NXT_CONFIG_TRACE_UART

NXT_CONFIG_TRACE_RTT

NXT_CONFIG_TRACE_TIMESTAMP_DWT

NXT_CONFIG_TRACE_ENABLE_ISR

NXT_CONFIG_TRACE_ENABLE_TIMERS
```

---

# 10. Performance Goals

Target

Event recording

< 1 µs

Context switch trace

< 20 cycles overhead

Memory

4 KB default

Maximum

64 KB

---

# 11. Phase Plan

## Phase 1

Basic recorder

- Ring buffer
- Timestamp
- ITM backend
- Scheduler events
- Mutex events

---

## Phase 2

Kernel coverage

- Timers
- Queue
- Semaphore
- ISR
- Panic

---

## Phase 3

Host tools

- Binary decoder
- CSV exporter
- JSON exporter
- Live console

---

## Phase 4

NxTrace Viewer

Custom desktop viewer

Features

- Timeline
- Task states
- CPU utilization
- Interrupt analysis
- Timer events
- Mutex ownership
- Statistics

---

## Phase 5

Advanced

- SMP support
- Cortex-A support
- Secure/Non-secure trace
- Network streaming
- Trace compression

---

# 12. Directory Structure

```
trace/

    nxt_trace.h
    nxt_trace.c

    nxt_trace_event.c
    nxt_trace_event.h

    nxt_trace_buffer.c
    nxt_trace_buffer.h

    nxt_trace_timestamp.c
    nxt_trace_timestamp.h

    nxt_trace_itm.c
    nxt_trace_uart.c
    nxt_trace_rtt.c

    nxt_trace_types.h
```

---

# 13. Future NxTrace Viewer

The long-term goal is to provide a professional desktop application comparable to commercial RTOS trace tools.

Planned features include:

- Live timeline
- Task execution graph
- CPU load visualization
- ISR timeline
- Mutex ownership graph
- Timer activity
- Event filtering
- Search
- Statistics dashboard
- Export to CSV and JSON
- Offline trace replay
- Multi-core visualization (future)

---

# 14. Compatibility

Current

- Cortex-M4
- STM32F4

Planned

- STM32MP2
- Cortex-A
- Multi-core
- Secure World / Non-secure World tracing

---

# 15. Design Philosophy

NxTrace is designed as a modular subsystem with clear separation of concerns:

- **Core** handles event recording and buffering.
- **Timestamp provider** abstracts hardware timers.
- **Transport layer** streams trace data over multiple interfaces.
- **Viewer** is independent of the target and can evolve without changing firmware.

This architecture allows embedded firmware to remain lightweight while supporting increasingly sophisticated debugging and performance analysis tools over time.