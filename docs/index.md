# NxtCore-SRT

## Secure Real-Time Operating System

NxtCore-SRT is a lightweight, modular real-time operating system designed for embedded systems.

The project focuses on deterministic scheduling, configurable kernel services, system calls, inter-task communication, synchronization, and tracing.

## Project Status

NxtCore-SRT is currently under active development. APIs, configuration options, internal interfaces, and kernel behavior may change between releases.

## Core Features

NxtCore-SRT provides:

* Task management
* Priority-based scheduling
* Round-robin scheduling policies
* Context switching
* Mutexes
* Semaphores
* Event flags
* Queues
* Mailboxes
* Stream buffers
* Timers
* Fixed-block memory pools
* Kernel statistics
* System calls
* Panic handling
* Trace infrastructure
* Configurable kernel features through Kconfig
* Hardware abstraction and architecture-specific ports
* Channel-based communication through `nxtChannel`
* Trace transport through `nxtTrace`
* Testing infrastructure through `nxtTest`

## Documentation

- [Getting started](guides/getting-started.md) covers the build, menuconfig, and reference generation.
- [Configuration](guides/configuration.md) covers Kconfig and the build profiles.
- [Testing](guides/testing.md) covers verification and trace-based validation.
- [Kernel architecture](architecture/kernel.md) covers scheduling, syscalls, ISR constraints, and component boundaries.
- [PendSV context switching](architecture/context-switch.md) covers the Cortex-M4 exception frame and switch path.

Doxygen generates the HTML API reference. NxtDoc generates an API and Kconfig index from the current build.

## Source Organization

The main source tree is organized into the following areas:

```text
api/
    Public API definitions

kernel/
    Core RTOS implementation

modules/
    Optional and higher-level NxtCore modules

port/
    Architecture and platform-specific code

docs/
    Human-written project documentation

tools/
    Development and documentation tools

cmake/
    CMake build infrastructure

config/
    Project configuration data
```

## Design Goals

NxtCore-SRT is designed around the following principles:

1. Deterministic real-time behavior
2. Small and understandable kernel components
3. Clear separation between kernel and application interfaces
4. Hardware and architecture portability
5. Configurable functionality
6. Strong internal interfaces
7. Traceability and observability
8. Testability
9. Maintainable embedded C code
10. Security-aware kernel design

## License

Refer to the project license for the applicable licensing terms.

## Versioning

NxtCore-SRT uses semantic versioning:

```text
MAJOR.MINOR.PATCH
```

The project version is defined by the NxtCore CMake configuration and is propagated to generated documentation.

## Development

NxtCore-SRT is an actively developed embedded operating-system project. Development documentation should be treated as authoritative for the current source tree, while generated API documentation reflects the exact source version used during the documentation build.
